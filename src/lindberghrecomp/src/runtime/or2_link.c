/* UDP transport for two linked OutRun cabinets on a home LAN. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "or2_link.h"


enum { LINK_MAGIC = 0x4c32524f, LINK_VERSION = 1 };
enum { PKT_HELLO = 1, PKT_HELLO_ACK, PKT_FRAME, PKT_PING, PKT_PAUSE, PKT_QUIT };
enum { FLAG_PAUSE = 1, FLAG_DROP = 2 };

#pragma pack(push, 1)
typedef struct {
 unsigned magic;
 unsigned char version, type, seat, flags;
 unsigned seq, ack, crc, hash;
 unsigned short payload_len, reserved;
 unsigned char payload[LINK_PACKET_BYTES];
} LinkWire;
#pragma pack(pop)

static LinkConfig g_cfg;
static SOCKET g_sock = INVALID_SOCKET;
static struct sockaddr_in g_peer;
static int g_seat, g_up, g_dropped, g_paused, g_peer_paused, g_wsa;
static unsigned g_last_rx_seq, g_peer_hash, g_desync;
static unsigned char g_last_peer[LINK_PACKET_BYTES];
static ULONGLONG g_last_rx;
static char g_status[160] = "LAN idle";

unsigned link_hash_bytes(const unsigned char *p, unsigned n)
{
 unsigned h = 2166136261u;
 for (unsigned i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
 return h;
}

void link_defaults(LinkConfig *cfg)
{
 memset(cfg, 0, sizeof *cfg);
 strcpy(cfg->peer, "192.168.0.2");
 cfg->port = 27015;
 cfg->role = 0;
 cfg->timeout_ms = 8000;
 cfg->delay = 1;
}

static void link_trim(char *s)
{
 size_t n = strlen(s);
 while (n && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ')) s[--n] = 0;
}

int link_load(const char *ini, LinkConfig *cfg)
{
 link_defaults(cfg);
 FILE *f = fopen(ini, "r");
 if (!f) return 0;
 char line[256];
 int in = 0, found = 0;
 while (fgets(line, sizeof line, f)) {
  link_trim(line);
  if (line[0] == '[') { in = strcmp(line, "[Link]") == 0; continue; }
  if (!in) continue;
  found = 1;
  if (!strncmp(line, "adapter=", 8)) snprintf(cfg->adapter, LINK_NAME_MAX, "%s", line + 8);
  else if (!strncmp(line, "bind=", 5)) snprintf(cfg->bind, LINK_IP_MAX, "%s", line + 5);
  else if (!strncmp(line, "peer=", 5)) snprintf(cfg->peer, LINK_IP_MAX, "%s", line + 5);
  else if (!strncmp(line, "port=", 5)) cfg->port = atoi(line + 5);
  else if (!strncmp(line, "timeout=", 8)) cfg->timeout_ms = atoi(line + 8) * 1000;
  else if (!strncmp(line, "delay=", 6)) cfg->delay = atoi(line + 6);
  else if (!strncmp(line, "role=", 5)) {
   if (!strcmp(line + 5, "host")) cfg->role = 1;
   else if (!strcmp(line + 5, "join")) cfg->role = 2;
   else cfg->role = 0;
  }
 }
 fclose(f);
 if (cfg->port < 1024 || cfg->port > 65535) cfg->port = 27015;
 if (cfg->timeout_ms < 2000) cfg->timeout_ms = 2000;
 if (cfg->timeout_ms > 30000) cfg->timeout_ms = 30000;
 if (cfg->delay < 0) cfg->delay = 0;
 if (cfg->delay > 4) cfg->delay = 4;
 return found;
}

int link_save(const char *ini, const LinkConfig *cfg)
{
 FILE *in = fopen(ini, "r");
 char *body = NULL;
 size_t cap = 0, len = 0;
 if (in) {
  char line[512];
  int skip = 0;
  while (fgets(line, sizeof line, in)) {
   char trim[512];
   strncpy(trim, line, sizeof trim - 1); trim[sizeof trim - 1] = 0; link_trim(trim);
   if (trim[0] == '[') skip = strcmp(trim, "[Link]") == 0;
   if (skip) continue;
   size_t n = strlen(line);
   if (len + n + 1 > cap) {
    cap = cap ? cap * 2 : 1024;
    while (len + n + 1 > cap) cap *= 2;
    char *next = realloc(body, cap);
    if (!next) { free(body); fclose(in); return 0; }
    body = next;
   }
   memcpy(body + len, line, n); len += n; body[len] = 0;
  }
  fclose(in);
 }
 char tmp[MAX_PATH + 8];
 snprintf(tmp, sizeof tmp, "%s.link.tmp", ini);
 FILE *out = fopen(tmp, "w");
 if (!out) { free(body); return 0; }
 if (body) fputs(body, out);
 if (len && body[len - 1] != '\n') fputc('\n', out);
 fprintf(out, "\n[Link]\nadapter=%s\nbind=%s\npeer=%s\nport=%d\nrole=%s\ntimeout=%d\ndelay=%d\n",
         cfg->adapter, cfg->bind, cfg->peer, cfg->port,
         cfg->role == 1 ? "host" : cfg->role == 2 ? "join" : "auto",
         cfg->timeout_ms / 1000, cfg->delay);
 int ok = !ferror(out);
 fclose(out);
 free(body);
 if (!ok || !MoveFileExA(tmp, ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
  DeleteFileA(tmp); return 0;
 }
 return 1;
}

int link_list_adapters(LinkAdapter *out, int max)
{
 ULONG size = 0;
 GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, NULL, &size);
 IP_ADAPTER_ADDRESSES *buf = size ? (IP_ADAPTER_ADDRESSES *)malloc(size) : NULL;
 if (!buf) return 0;
 if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, buf, &size) != NO_ERROR) {
  free(buf); return 0;
 }
 int n = 0;
 for (IP_ADAPTER_ADDRESSES *a = buf; a && n < max; a = a->Next) {
  if (a->OperStatus != IfOperStatusUp) continue;
  if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
  for (IP_ADAPTER_UNICAST_ADDRESS *u = a->FirstUnicastAddress; u && n < max; u = u->Next) {
   struct sockaddr_in *sin = (struct sockaddr_in *)u->Address.lpSockaddr;
   if (!sin || sin->sin_family != AF_INET) continue;
   char ip[LINK_IP_MAX];
   if (!inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof ip)) continue;
   if (!strncmp(ip, "169.254.", 8)) continue;
   WideCharToMultiByte(CP_UTF8, 0, a->FriendlyName, -1, out[n].name, LINK_NAME_MAX, NULL, NULL);
   snprintf(out[n].ip, LINK_IP_MAX, "%s", ip);
   n++;
  }
 }
 free(buf);
 return n;
}

int link_wanted(void)
{
 const char *v = getenv("OR2_LINK");
 return v && *v && *v != '0';
}

int link_active(void) { return g_up && !g_dropped; }
int link_dropped(void) { return g_dropped; }
int link_peer_paused(void) { return g_peer_paused; }
const char *link_status(void) { return g_status; }
void link_set_paused(int paused) { g_paused = paused; }

static int link_wsa(void)
{
 if (g_wsa) return 1;
 WSADATA w;
 if (WSAStartup(MAKEWORD(2, 2), &w)) return 0;
 g_wsa = 1;
 return 1;
}

static void link_fill(LinkWire *p, unsigned char type, unsigned seq, const unsigned char *payload, unsigned hash)
{
 memset(p, 0, sizeof *p);
 p->magic = LINK_MAGIC;
 p->version = LINK_VERSION;
 p->type = type;
 p->seat = (unsigned char)g_seat;
 p->flags = (unsigned char)((g_paused ? FLAG_PAUSE : 0) | (g_dropped ? FLAG_DROP : 0));
 p->seq = seq;
 p->ack = g_last_rx_seq;
 p->hash = hash;
 if (payload) {
  memcpy(p->payload, payload, LINK_PACKET_BYTES);
  p->payload_len = LINK_PACKET_BYTES;
  p->crc = link_hash_bytes(payload, LINK_PACKET_BYTES);
 }
}

static int link_send(const LinkWire *p)
{
 int n = (int)(sizeof *p - LINK_PACKET_BYTES + p->payload_len);
 return sendto(g_sock, (const char *)p, n, 0, (struct sockaddr *)&g_peer, sizeof g_peer) == n;
}

static int link_recv(LinkWire *p, int wait_ms)
{
 fd_set fds; FD_ZERO(&fds); FD_SET(g_sock, &fds);
 struct timeval tv; tv.tv_sec = wait_ms / 1000; tv.tv_usec = (wait_ms % 1000) * 1000;
 if (select((int)g_sock + 1, &fds, NULL, NULL, wait_ms < 0 ? NULL : &tv) <= 0) return 0;
 struct sockaddr_in from; int fromlen = sizeof from;
 int n = recvfrom(g_sock, (char *)p, sizeof *p, 0, (struct sockaddr *)&from, &fromlen);
  if (n < (int)(sizeof *p - LINK_PACKET_BYTES)) return 0;
 if (p->magic != LINK_MAGIC || p->version != LINK_VERSION) return 0;
 if (p->payload_len > LINK_PACKET_BYTES) return 0;
 if (p->seat && g_seat && p->seat == (unsigned char)g_seat) return 0;
 if (g_peer.sin_addr.s_addr && from.sin_addr.s_addr != g_peer.sin_addr.s_addr) return 0;
 if (!g_peer.sin_addr.s_addr) g_peer = from;
 g_last_rx = GetTickCount64();
 g_peer_paused = (p->flags & FLAG_PAUSE) != 0;
 if (p->flags & FLAG_DROP) g_dropped = 1;
 if (p->type == PKT_FRAME && p->payload_len == LINK_PACKET_BYTES) {
  if (p->crc != link_hash_bytes(p->payload, LINK_PACKET_BYTES)) return 0;
  memcpy(g_last_peer, p->payload, LINK_PACKET_BYTES);
  if (p->seq >= g_last_rx_seq) g_last_rx_seq = p->seq;
  if (p->hash && g_peer_hash && p->hash != g_peer_hash) g_desync++;
  else g_desync = 0;
  g_peer_hash = p->hash;
 }
 return 1;
}

static int link_bind_socket(const LinkConfig *cfg)
{
 g_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
 if (g_sock == INVALID_SOCKET) return 0;
 BOOL reuse = TRUE;
 setsockopt(g_sock, SOL_SOCKET, SO_REUSEADDR, (char *)&reuse, sizeof reuse);
 u_long nb = 1; ioctlsocket(g_sock, FIONBIO, &nb);
 struct sockaddr_in local; memset(&local, 0, sizeof local);
 local.sin_family = AF_INET;
 local.sin_port = htons((unsigned short)cfg->port);
 local.sin_addr.s_addr = htonl(INADDR_ANY);
 if (cfg->bind[0] && inet_pton(AF_INET, cfg->bind, &local.sin_addr) != 1)
  local.sin_addr.s_addr = htonl(INADDR_ANY);
 if (bind(g_sock, (struct sockaddr *)&local, sizeof local)) {
  closesocket(g_sock); g_sock = INVALID_SOCKET; return 0;
 }
 return 1;
}

static unsigned link_ip_value(const char *ip)
{
 struct in_addr a; if (inet_pton(AF_INET, ip, &a) != 1) return 0;
 return ntohl(a.s_addr);
}

int link_begin(const LinkConfig *cfg, int *seat)
{
 link_end();
 g_cfg = *cfg;
 snprintf(g_status, sizeof g_status, "Looking for the other cabinet");
 if (!link_wsa() || !link_bind_socket(cfg)) {
  snprintf(g_status, sizeof g_status, "Could not bind UDP %d", cfg->port);
  return 0;
 }
 memset(&g_peer, 0, sizeof g_peer);
 g_peer.sin_family = AF_INET;
 g_peer.sin_port = htons((unsigned short)cfg->port);
 if (cfg->peer[0] && inet_pton(AF_INET, cfg->peer, &g_peer.sin_addr) != 1)
  g_peer.sin_addr.s_addr = 0;
 g_seat = cfg->role == 2 ? 2 : 1;
 if (cfg->role == 0 && cfg->bind[0] && cfg->peer[0])
  g_seat = link_ip_value(cfg->bind) <= link_ip_value(cfg->peer) ? 1 : 2;
 g_dropped = g_paused = g_peer_paused = 0;
 g_last_rx_seq = g_peer_hash = g_desync = 0;
 memset(g_last_peer, 0, sizeof g_last_peer);
 ULONGLONG start = GetTickCount64();
 int acked = 0;
 while (GetTickCount64() - start < (ULONGLONG)cfg->timeout_ms) {
  LinkWire out, in;
  link_fill(&out, acked ? PKT_HELLO_ACK : PKT_HELLO, 0, NULL, 0);
  if (g_peer.sin_addr.s_addr) link_send(&out);
  if (link_recv(&in, 50)) {
   if (in.type == PKT_HELLO || in.type == PKT_HELLO_ACK) {
    if (cfg->role == 0 && in.seat) g_seat = in.seat == 1 ? 2 : 1;
    if (in.type == PKT_HELLO) {
     link_fill(&out, PKT_HELLO_ACK, 0, NULL, 0);
     link_send(&out);
    }
    if (in.type == PKT_HELLO_ACK || acked) { acked = 1; if (in.type == PKT_HELLO_ACK) break; }
    acked = 1;
   }
  }
  if (acked && GetTickCount64() - start > 400 && g_last_rx) break;
 }
 if (!acked || !g_last_rx) {
  snprintf(g_status, sizeof g_status, "No peer on UDP %d", cfg->port);
  link_end();
  return 0;
 }
 g_up = 1;
 g_last_rx = GetTickCount64();
 *seat = g_seat;
 snprintf(g_status, sizeof g_status, "Linked as cabinet %d", g_seat);
 fprintf(stderr, "[link] seat %d peer %s:%d bind %s\n", g_seat, cfg->peer, cfg->port, cfg->bind[0] ? cfg->bind : "any");
 return 1;
}

void link_end(void)
{
 if (g_sock != INVALID_SOCKET) {
  if (g_up) {
   LinkWire q; link_fill(&q, PKT_QUIT, 0, NULL, 0); link_send(&q);
  }
  closesocket(g_sock); g_sock = INVALID_SOCKET;
 }
 g_up = 0;
}

int link_exchange(int seat, unsigned seq, const unsigned char *tx,
                  unsigned char *rx_local, unsigned char *rx_peer, unsigned hash)
{
 (void)seat;
 memcpy(rx_local, tx, LINK_PACKET_BYTES);
 if (g_dropped || !g_up) {
  memcpy(rx_peer, g_last_peer, LINK_PACKET_BYTES);
  return 1;
 }
 LinkWire out, in;
 unsigned wait_seq = seq > (unsigned)g_cfg.delay ? seq - (unsigned)g_cfg.delay : seq;
 for (int i = 0; i < g_cfg.delay; i++) {
  link_fill(&out, PKT_FRAME, seq, tx, hash);
  link_send(&out);
 }
 link_fill(&out, PKT_FRAME, seq, tx, hash);
 link_send(&out);
 ULONGLONG start = GetTickCount64();
 int got = g_last_rx_seq >= wait_seq && wait_seq > 0;
 while (!got) {
  if (link_recv(&in, 8)) {
   if (in.type == PKT_QUIT) { g_dropped = 1; break; }
   if (in.type == PKT_FRAME && in.seq >= wait_seq) got = 1;
   if (in.type == PKT_HELLO || in.type == PKT_PING || in.type == PKT_PAUSE) {
    link_fill(&out, PKT_PING, seq, NULL, hash); link_send(&out);
   }
  } else {
   link_fill(&out, g_paused ? PKT_PAUSE : PKT_FRAME, seq, tx, hash);
   link_send(&out);
  }
  ULONGLONG silent = GetTickCount64() - g_last_rx;
  ULONGLONG limit = (g_paused || g_peer_paused) ? 60000 : 2500;
  if (silent > limit || GetTickCount64() - start > limit) {
   g_dropped = 1;
   snprintf(g_status, sizeof g_status, "Peer lost, continuing this cabinet");
   fprintf(stderr, "[link] peer timeout at seq %u, holding last remote frame\n", seq);
   break;
  }
  if (g_desync > 45) {
   fprintf(stderr, "[link] desync hash mismatch seq %u local %08x peer %08x\n", seq, hash, g_peer_hash);
   g_desync = 0;
  }
 }
 memcpy(rx_peer, g_last_peer, LINK_PACKET_BYTES);
 return 1;
}
