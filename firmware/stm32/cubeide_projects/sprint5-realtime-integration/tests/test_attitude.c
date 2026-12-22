#include "attitude_estimator.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#define PI 3.14159265358979323846f
static void near(float a,float b,float tol) { if (!(fabsf(a-b)<=tol)) { fprintf(stderr,"got %f expected %f\n",a,b); assert(0); } }
static void angles(AttitudeEstimator *s,float r[3]) {float a[3]; Attitude_GetEuler(s,a,r);}
int main(void) {
    AttitudeEstimator s; float r[3],abs[3];
    const float up[3]={0,0,1},down[3]={0,0,-1},zero[3]={0,0,0},mag[3]={50,0,30};
    Attitude_Reset(&s); assert(!Attitude_Update(&s,up,zero,NULL,.01f));
    assert(!Attitude_Init(&s,zero)); assert(Attitude_Init(&s,down));
    Attitude_GetEuler(&s,abs,r); near(fabsf(abs[0]),180,.01f); for(int i=0;i<3;i++)near(r[i],0,.01f);
    for(int i=0;i<1000;i++)assert(Attitude_Update(&s,down,zero,NULL,.01f));
    angles(&s,r); for(int i=0;i<3;i++)near(r[i],0,.01f);
    /* Upside-down sensor rotating about own Z: relative yaw still positive. */
    float wz[3]={0,0,PI/2};
    for(int i=0;i<100;i++)assert(Attitude_Update(&s,down,wz,NULL,.01f));
    angles(&s,r); near(r[2],90,.02f);
    assert(Attitude_Init(&s,up)); assert(Attitude_SetMagReference(&s,mag));
    /* Correct field, 90 deg positive yaw over 1 sec. */
    for(int i=0;i<100;i++) { float t=i*PI/200; float m[3]={50*cosf(t),-50*sinf(t),30}; assert(Attitude_Update(&s,up,wz,m,.01f)); assert(s.mag_used); }
    angles(&s,r); near(r[2],90,.05f);
    const float rotated[3]={0,-50,30}, bias[3]={0,0,.02f};
    for(int i=0;i<1000;i++)assert(Attitude_Update(&s,up,bias,rotated,.01f));
    angles(&s,r); near(r[2],91.146f,.05f);
    float bad[3]={0,-150,90}; assert(Attitude_Update(&s,up,zero,bad,.01f));assert(!s.mag_used);
    float opposite[3]={0,50,30}; assert(Attitude_Update(&s,up,zero,opposite,.01f));assert(!s.mag_used);
    float dynamic[3]={0,0,2}; assert(Attitude_Update(&s,dynamic,zero,NULL,.01f));assert(!s.accel_used);
    assert(!Attitude_Update(&s,up,zero,NULL,.1f));assert(!Attitude_Update(&s,up,zero,NULL,0));
    float nanrate[3]={NAN,0,0};assert(!Attitude_Update(&s,up,nanrate,NULL,.01f));
    /* Roll convergence from erroneous +20 degree tilt with actual stationary up. */
    float tilted[3]={0,sinf(PI/9),cosf(PI/9)}; assert(Attitude_Init(&s,tilted));
    for(int i=0;i<500;i++)assert(Attitude_Update(&s,up,zero,NULL,.01f));
    Attitude_GetEuler(&s,abs,r); near(abs[0],0,.01f); near(r[0],-20,.01f);
    /* Pitch motion, physical acceleration rotated into body. */
    assert(Attitude_Init(&s,up)); float wy[3]={0,PI/4,0};
    for(int i=0;i<100;i++) {float t=i*PI/400;float a[3]={-sinf(t),0,cosf(t)};assert(Attitude_Update(&s,a,wy,NULL,.01f));}
    angles(&s,r);near(r[1],45,.03f);
    near(s.q.w*s.q.w+s.q.x*s.q.x+s.q.y*s.q.y+s.q.z*s.q.z,1,.00001f);
    puts("PASS: invalid init, upside-down reference, stationary, yaw integration, magnetic correction/rejection, acceleration rejection, dt/NaN rejection, roll convergence, pitch rotation, unit quaternion");
}
