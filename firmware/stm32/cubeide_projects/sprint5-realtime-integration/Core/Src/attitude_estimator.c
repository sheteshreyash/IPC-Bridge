/*
 * attitude_estimator.c
 *
 *  Created on: Dec 10, 2026
 *      Author: msi_katana_12
 */

#include "attitude_estimator.h"
#include <math.h>
#include <stddef.h>
#define RAD2DEG 57.29577951308232f
#define KP_ACCEL 2.0f
#define KP_MAG 1.0f
/* Engineering gates, not sensor accuracy specs. */
static float dot(const float a[3], const float b[3]) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
static void cross(const float a[3], const float b[3], float c[3]) {
    c[0]=a[1]*b[2]-a[2]*b[1]; c[1]=a[2]*b[0]-a[0]*b[2]; c[2]=a[0]*b[1]-a[1]*b[0];
}
static int unit(const float a[3], float v[3], float lo, float hi) {
    float n=sqrtf(dot(a,a));
    if (!(n>=lo && n<=hi) || n<=0.0f) return 0;
    for (int i=0;i<3;i++) v[i]=a[i]/n;
    return 1;
}
static AttitudeQuat mul(AttitudeQuat a, AttitudeQuat b) {
    return (AttitudeQuat){a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
        a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
        a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
        a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
static AttitudeQuat qconj(AttitudeQuat q) { return (AttitudeQuat){q.w,-q.x,-q.y,-q.z}; }
static int normalize(AttitudeQuat *q) {
    float n=sqrtf(q->w*q->w+q->x*q->x+q->y*q->y+q->z*q->z);
    if (!(n>0.01f && n<100.0f)) return 0;
    q->w/=n; q->x/=n; q->y/=n; q->z/=n; return 1;
}
static void rotate(AttitudeQuat q, const float v[3], float out[3]) {
    AttitudeQuat p=mul(mul(q,(AttitudeQuat){0,v[0],v[1],v[2]}),qconj(q));
    out[0]=p.x; out[1]=p.y; out[2]=p.z;
}
static void up_body(AttitudeQuat q, float up[3]) {
    const float z[3]={0,0,1}; rotate(qconj(q),z,up);
}
static int horizontal(const float a[3], const float up[3], float h[3]) {
    float v[3], d=dot(a,up);
    for (int i=0;i<3;i++) v[i]=a[i]-d*up[i];
    return unit(v,h,0.15f,1.01f);
}
void Attitude_Reset(AttitudeEstimator *s) {
    *s=(AttitudeEstimator){0}; s->q.w=s->reference.w=1.0f;
}
int Attitude_Init(AttitudeEstimator *s, const float a[3]) {
    float u[3];
    if (!unit(a,u,0.85f,1.15f)) return 0;
    /* ZYX yaw=0, including upside-down start. At vertical X, roll arbitrary. */
    float roll=atan2f(u[1],u[2]);
    float pitch=atan2f(-u[0],sqrtf(u[1]*u[1]+u[2]*u[2]));
    float cr=cosf(roll*0.5f),sr=sinf(roll*0.5f),cp=cosf(pitch*0.5f),sp=sinf(pitch*0.5f);
    AttitudeQuat q={cp*cr,cp*sr,sp*cr,-sp*sr};
    if (!normalize(&q)) return 0;
    Attitude_Reset(s); s->q=s->reference=q; s->initialized=1; return 1;
}
int Attitude_SetMagReference(AttitudeEstimator *s, const float m[3]) {
    float u[3], world[3], h[3], z[3]={0,0,1};
    if (!s->initialized || s->mag_reference || !m || !unit(m,u,10.0f,150.0f)) return 0;
    rotate(s->q,u,world);
    if (!horizontal(world,z,h)) return 0;
    for(int i=0;i<3;i++) s->mag_world[i]=h[i];
    s->mag_norm=sqrtf(dot(m,m)); s->mag_reference=1; return 1;
}
int Attitude_Update(AttitudeEstimator *s, const float a[3], const float g[3], const float *m, float dt) {
    s->accel_used=s->mag_used=0;
    if (!s->initialized || !(dt>=0.002f && dt<=0.030f)) return 0;
    for(int i=0;i<3;i++) if (!(fabsf(g[i])<=9.1f)) return 0;
    float up[3],u[3],e[3],w[3]={g[0],g[1],g[2]};
    up_body(s->q,up);
    /* Measured x predicted direction gives correction in sensor frame. */
    if (unit(a,u,0.85f,1.15f)) {
        cross(u,up,e);
        for(int i=0;i<3;i++) w[i]+=KP_ACCEL*e[i];
        s->accel_used=1;
    }
    if (m && s->mag_reference && unit(m,u,0.75f*s->mag_norm,1.25f*s->mag_norm)) {
        float measured[3],predicted[3];
        rotate(qconj(s->q),s->mag_world,predicted);
        if (horizontal(u,up,measured) && dot(measured,predicted)>0.7071067f) {
            cross(measured,predicted,e);
            float yaw_error=dot(e,up);
            for(int i=0;i<3;i++) w[i]+=KP_MAG*yaw_error*up[i];
            s->mag_used=1;
        }
    }
    /* Finite rotation increment: q_new=q*exp(omega*dt/2). */
    float n=sqrtf(dot(w,w)), half=0.5f*n*dt;
    float k=n>1e-6f?sinf(half)/n:0.5f*dt;
    AttitudeQuat next=mul(s->q,(AttitudeQuat){cosf(half),k*w[0],k*w[1],k*w[2]});
    if (!normalize(&next)) { s->accel_used=s->mag_used=0; return 0; }
    s->q=next; return 1;
}
static void euler(AttitudeQuat q,float a[3]) {
    float p=2.0f*(q.w*q.y-q.z*q.x);
    if(p>1.0f)p=1.0f;
    if(p< -1.0f)p=-1.0f;
    a[0]=RAD2DEG*atan2f(2.0f*(q.w*q.x+q.y*q.z),1.0f-2.0f*(q.x*q.x+q.y*q.y));
    a[1]=RAD2DEG*asinf(p);
    a[2]=RAD2DEG*atan2f(2.0f*(q.w*q.z+q.x*q.y),1.0f-2.0f*(q.y*q.y+q.z*q.z));
}
void Attitude_GetEuler(const AttitudeEstimator *s,float absolute[3],float relative[3]) {
    euler(s->q,absolute); euler(mul(qconj(s->reference),s->q),relative);
}
