/* Steering-wheel force feedback for the OutRun drive board. */
typedef struct {
 int enable,strength,constant,spring,damper,rumble,invert,minforce,log;
 char device[96];
} WheelConfig;
extern WheelConfig currentWheel,draftWheel;
void wheel_defaults(WheelConfig *w);
void wheel_load(const char *path,WheelConfig *w);
void wheel_save(const char *path,const WheelConfig *w);
void wheel_ffb_start(void);
void wheel_ffb_stop(void);
void wheel_ffb_tick(void);
int wheel_ffb_test(void);
int wheel_device_count(void);
const char *wheel_device_name(int i);
int wheel_device_index(const char *name);
int driveboard_open(const char *path);
int driveboard_is(int fd);
int driveboard_read(unsigned char *p,unsigned n);
int driveboard_write(const unsigned char *p,unsigned n);
void driveboard_close(void);
