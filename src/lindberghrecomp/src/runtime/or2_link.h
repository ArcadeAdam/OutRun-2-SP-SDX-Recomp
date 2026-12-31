/* LAN cabinet link for OutRun 2 SP SDX. Reuses the original 0x4e0-byte
   CommRace frame that split-screen already exchanges locally. */
#ifndef OR2_LINK_H
#define OR2_LINK_H

enum { LINK_PACKET_BYTES = 0x4e0, LINK_ADAPTER_MAX = 16, LINK_NAME_MAX = 128, LINK_IP_MAX = 64 };

typedef struct {
 char adapter[LINK_NAME_MAX];
 char bind[LINK_IP_MAX];
 char peer[LINK_IP_MAX];
 int port;
 int role;       /* 0 auto, 1 host / seat 1, 2 join / seat 2 */
 int timeout_ms; /* handshake timeout before solo fallback */
 int delay;      /* extra lockstep frames, 0-4 */
} LinkConfig;

typedef struct {
 char name[LINK_NAME_MAX];
 char ip[LINK_IP_MAX];
} LinkAdapter;

void link_defaults(LinkConfig *cfg);
int  link_load(const char *ini, LinkConfig *cfg);
int  link_save(const char *ini, const LinkConfig *cfg);
int  link_list_adapters(LinkAdapter *out, int max);
int  link_wanted(void);
int  link_begin(const LinkConfig *cfg, int *seat);
void link_end(void);
int  link_active(void);
int  link_dropped(void);
int  link_peer_paused(void);
void link_set_paused(int paused);
int  link_exchange(int seat, unsigned seq, const unsigned char *tx,
                   unsigned char *rx_local, unsigned char *rx_peer, unsigned hash);
unsigned link_hash_bytes(const unsigned char *p, unsigned n);
const char *link_status(void);

#endif
