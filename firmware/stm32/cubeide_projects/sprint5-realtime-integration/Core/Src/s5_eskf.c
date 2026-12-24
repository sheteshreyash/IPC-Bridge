#include "s5_eskf.h"
#include <math.h>

static float dot(const float *a,const float *b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
static void cross(const float *a,const float *b,float *c) {
    for(int i=0;i<3;i++) {
        int j=(i+1)%3,k=(i+2)%3;
        c[i]=a[j]*b[k]-a[k]*b[j];
    }
}
static void rotate(AttitudeQuat q,const float *v,float *out,int inverse) {
    float u[]={q.x,q.y,q.z},t[3],r[3];
    cross(u,v,t); cross(u,t,r);
    for(int i=0;i<3;i++) out[i]=v[i]+2*(r[i]+(inverse?-q.w:q.w)*t[i]);
}
static int inject(AttitudeQuat *q,const float *d) {
    float n=sqrtf(dot(d,d)), k=n<1e-6f?0.5f:sinf(n/2)/n, c=cosf(n/2);
    float u[]={q->x,q->y,q->z}, t[3];
    cross(u,d,t);
    for(int i=0;i<3;i++) t[i]=c*u[i]+k*(q->w*d[i]+t[i]);
    float w=c*q->w-k*dot(u,d);
    float norm=sqrtf(w*w+dot(t,t));
    if(!(norm>0.5f && isfinite(norm))) return 0;
    *q=(AttitudeQuat){w/norm,t[0]/norm,t[1]/norm,t[2]/norm};
    return 1;
}
static void identity(Matrix6 a) {
    for(int i=0;i<6;i++) for(int j=0;j<6;j++) a[i][j]=(i==j);
}
/* Top left block I - scale [d]x */
static void perturb(Matrix6 a,const float *d,float scale) {
    identity(a);
    for(int i=0;i<3;i++) {
        int j=(i+1)%3,k=(i+2)%3;
        a[j][k]=scale*d[i]; a[k][j]=-scale*d[i];
    }
}
static void transform(S5Eskf *e) {
    for(int i=0;i<6;i++) for(int j=0;j<6;j++) {
        float v=0;
        for(int k=0;k<6;k++) v+=e->transform[i][k]*e->p[k][j];
        e->scratch[i][j]=v;
    }
    for(int i=0;i<6;i++) for(int j=0;j<=i;j++) {
        float v=0;
        for(int k=0;k<6;k++) v+=e->scratch[i][k]*e->transform[j][k];
        e->p[i][j]=e->p[j][i]=v;
    }
}
void Eskf_Init(S5Eskf *e,const AttitudeEstimator *initial) {
    *e=(S5Eskf){0};
    e->pose=*initial;
    e->pose.mag_reference=0;
    for(int i=0;i<6;i++) e->p[i][i]=i<3?0.01f:0.0001f;
}
/* Project both direction residuals and Jacobian onto the tangent plane.
 * Solve the two-dimensional innovation by Cholesky substitution. */
static int observe(S5Eskf *e,const float *z,const float *ref,float variance,int id) {
    float h[3],axis[]={1,0,0},t[2][3],H[2][3],y[2],B[6][2],K[6][2],dx[6];
    rotate(e->pose.q,ref,h,1);
    if(dot(h,z)<0.7f) return 0; /* tangent projection aliases antipodes */
    if(fabsf(h[0])>0.8f) { axis[0]=0; axis[1]=1; }
    cross(h,axis,t[0]);
    float n=sqrtf(dot(t[0],t[0]));
    for(int i=0;i<3;i++) t[0][i]/=n;
    cross(h,t[0],t[1]);
    for(int r=0;r<2;r++) {
        y[r]=dot(t[r],z)-dot(t[r],h);
        cross(t[r],h,H[r]);
        for(int i=0;i<6;i++) B[i][r]=dot(e->p[i],H[r]);
    }
    float a=variance,b=0,c=variance;
    for(int i=0;i<3;i++) {
        a+=H[0][i]*B[i][0]; b+=H[1][i]*B[i][0]; c+=H[1][i]*B[i][1];
    }
    if(!(a>0)) return -1;
    float l=sqrtf(a),m=b/l;
    if(!(c>m*m)) return -1;
    float p=sqrtf(c-m*m),u=y[0]/l,v=(y[1]-m*u)/p;
    e->nis[id]=u*u+v*v;
    if(!isfinite(e->nis[id])) return -1;
    if(e->nis[id]>9.21f) return 0;
    identity(e->transform);
    for(int i=0;i<6;i++) {
        float x=B[i][0]/l;
        K[i][1]=(B[i][1]-m*x)/(p*p);
        K[i][0]=(x-m*K[i][1])/l;
    }
    /* Gravity cannot directly correct heading. Use the constrained gain
     * for both the state injection and the Joseph covariance update. */
    if(id==0 && !e->pose.mag_reference) {
        for(int base=0;base<=3;base+=3) for(int r=0;r<2;r++) {
            float along=0;
            for(int j=0;j<3;j++) along+=h[j]*K[base+j][r];
            along/=dot(h,h);
            for(int j=0;j<3;j++) K[base+j][r]-=along*h[j];
        }
    }
    for(int i=0;i<6;i++) {
        dx[i]=K[i][0]*y[0]+K[i][1]*y[1];
        for(int j=0;j<3;j++)
            e->transform[i][j]-=K[i][0]*H[0][j]+K[i][1]*H[1][j];
    }
    transform(e); /* Joseph form */
    for(int i=0;i<6;i++) for(int j=0;j<6;j++)
        e->p[i][j]+=variance*(K[i][0]*K[j][0]+K[i][1]*K[j][1]);
    if(!inject(&e->pose.q,dx)) return -1;
    for(int i=0;i<3;i++) e->bias[i]+=dx[i+3];
    perturb(e->transform,dx,0.5f);
    transform(e);
    return 1;
}
int Eskf_Step(S5Eskf *e,const float *a,const float *gyro,const float *mag,
              float dt,int capture_field) {
    if(!(dt>=0.002f && dt<=0.030f)) return 0;
    float d[3],z[3],up[]={0,0,1};
    for(int i=0;i<3;i++) {
        if(!(fabsf(gyro[i])<=9.1f)) return 0;
        d[i]=(gyro[i]-e->bias[i])*dt;
    }
    if(!inject(&e->pose.q,d)) return 0;
    perturb(e->transform,d,1);
    for(int i=0;i<3;i++) e->transform[i][i+3]=-dt;
    transform(e);
    /* With no field reference, heading is an arbitrary gauge. Keep only
     * tilt and bias covariance, with a small positive numerical floor
     * along the gauge axis. P is NOT an absolute heading confidence.
     * The first magnetic reference, if acquired, is local to that pose. */
    if(!e->pose.mag_reference) {
        float h[3];
        rotate(e->pose.q,up,h,1);
        float norm2=dot(h,h);
        identity(e->transform);
        for(int i=0;i<3;i++) for(int j=0;j<3;j++)
            e->transform[i][j]-=h[i]*h[j]/norm2;
        transform(e);
        for(int i=0;i<3;i++) for(int j=0;j<3;j++)
            e->p[i][j]+=1e-6f*h[i]*h[j]/norm2;
    }
    /* First-order Qd. Provisional white rate and bias walk densities. */
    for(int i=0;i<6;i++) e->p[i][i]+=dt*(i<3?4e-6f:4e-10f);
    e->pose.accel_used=e->pose.mag_used=0;
    float n=sqrtf(dot(a,a));
    int used=0;
    if(n>=0.90f && n<=1.10f) {
        for(int i=0;i<3;i++) z[i]=a[i]/n;
        used=observe(e,z,up,0.0009f,0);
        if(used<0) return 0;
    }
    e->pose.accel_used=used;
    if(!used) e->rejected[0]++;
    if(mag) {
        n=sqrtf(dot(mag,mag));
        used=0;
        if(capture_field && !e->pose.mag_reference &&
           Attitude_SetMagReference(&e->pose,mag)) {
            for(int i=0;i<3;i++) z[i]=mag[i]/n;
            rotate(e->pose.q,z,e->field,0);
        } else if(e->pose.mag_reference && fabsf(n-e->pose.mag_norm)<0.2f*e->pose.mag_norm) {
            for(int i=0;i<3;i++) z[i]=mag[i]/n;
            used=observe(e,z,e->field,0.0064f,1);
            if(used<0) return 0;
        }
        if(!used && e->pose.mag_reference && !capture_field) e->rejected[1]++;
        e->pose.mag_used=used;
    }
    for(int i=0;i<6;i++) {
        if(!(e->p[i][i]>0)) return 0;
        for(int j=0;j<6;j++) if(!isfinite(e->p[i][j])) return 0;
    }
    return 1;
}
