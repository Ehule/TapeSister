#include "tapesister/ferrite.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"Ferrite failure line %d: %s\n",__LINE__,#x);return 1;}} while(0)
static double measured(TsFerrite *f,const TsFerriteControls *c,int side,float hz)
{
    double in=0,out=0;
    for(int i=0;i<48000;++i){
        float l=.01f*sinf(6.28318530718f*hz*i/48000),r=l,x=l;
        ts_ferrite_process(f,c,&l,&r,1,0,1,NULL);
        if(i>12000){in+=x*x;out+=(side?r:l)*(side?r:l);}
    }
    return 10*log10(out/in);
}
int main(void)
{
    TsFerriteControls c,d;TsFerrite f;ts_ferrite_default(&c);
    CHECK(ts_ferrite_valid(&c));ts_ferrite_init(&f,48000);
    float l=.125f,r=-.25f;ts_ferrite_process(&f,&c,&l,&r,1,0,1,NULL);CHECK(l==.125f && r==-.25f);
    c.value[0][0][TS_FE_OG_GAIN]=1;float hz=ts_ferrite_value(0,TS_FE_OG_FREQ,.5f);
    CHECK(fabs(ts_ferrite_response_db(&c,0,48000,hz)-10)<.03);
    CHECK(fabs(measured(&f,&c,0,hz)-10)<.1);CHECK(fabs(measured(&f,&c,1,hz)-10)<.1);
    c.dual=1;CHECK(fabs(measured(&f,&c,1,hz))<.05);
    l=.1f;r=0;ts_ferrite_init(&f,48000);
    for(int i=0;i<4096;++i){l=i==0?.1f:0;r=0;ts_ferrite_process(&f,&c,&l,&r,1,0,1,NULL);CHECK(r==0);}
    c.mode=1;c.value[0][3][TS_FE_BOOST_GAIN]=c.value[0][3][TS_FE_CUT_GAIN]=.5f;
    c.value[0][3][TS_FE_CUT_FREQ]=c.value[0][3][TS_FE_BOOST_FREQ];
    c.value[0][3][TS_FE_CUT_Q]=c.value[0][3][TS_FE_BOOST_Q];
    CHECK(fabs(ts_ferrite_response_db(&c,0,48000,800))<.02);
    CHECK(fabs(measured(&f,&c,0,800))<.1);
    c.value[0][3][TS_FE_CUT_FREQ]=.8f;
    CHECK(fabs(ts_ferrite_response_db(&c,0,48000,800))>.5);
    float total[31],positive[31],negative[31];
    ts_ferrite_response_plot(&c,0,48000,20,20000,total,positive,negative,31);
    for(int i=0;i<31;++i){
        float at=20*powf(1000,i/30.f);
        CHECK(fabs(total[i]-ts_ferrite_response_db(&c,0,48000,at))<.02);
        CHECK(fabs(total[i]-positive[i]-negative[i])<.001);
        CHECK(positive[i]>=-.01f && negative[i]<=.01f);
    }
    CHECK(fabs(measured(&f,&c,0,800)-ts_ferrite_response_db(&c,0,48000,800))<.1);
    /* Toggle a band without altering gain or frequency; both sections of
       Experimental disappear, other bands and the other channel remain. */
    c.bypass_bands[1][0]=1u<<3;
    CHECK(ts_ferrite_band_bypassed(&c,0,3) && !ts_ferrite_band_bypassed(&c,1,3));
    CHECK(ts_ferrite_response_db(&c,0,48000,800)==0);
    ts_ferrite_response_plot(&c,0,48000,20,20000,total,positive,negative,31);
    for(int i=0;i<31;++i)CHECK(total[i]==0 && positive[i]==0 && negative[i]==0);
    CHECK(fabs(measured(&f,&c,0,800))<.05);
    CHECK(c.value[0][3][TS_FE_BOOST_GAIN]==.5f && c.value[0][3][TS_FE_CUT_FREQ]==.8f);
    c.bypass_bands[1][0]=0;CHECK(fabs(measured(&f,&c,0,800)-ts_ferrite_response_db(&c,0,48000,800))<.1);
    c.mode=0;c.dual=0;c.bypass_bands[0][0]=1;CHECK(ts_ferrite_response_db(&c,0,48000,hz)==0 && ts_ferrite_response_db(&c,1,48000,hz)==0);
    CHECK(fabs(measured(&f,&c,1,hz))<.05);
    c.bypass_bands[0][0]=0;CHECK(fabs(measured(&f,&c,1,hz)-10)<.1);
    c.drive[0]=.3f;c.drive[1]=.7f;c.value[1][7][TS_FE_CUT_GAIN]=.83f;
    c.bypass=1;
    for(int i=0;i<4096;++i){
        l=.125f;r=-.25f;float dry=0;
        ts_ferrite_process(&f,&c,&l,&r,1,6,1,&dry);
        if(i>2048)CHECK(l==.125f && r==-.25f && dry==1);
    }
    CHECK(ts_ferrite_response_db(&c,0,48000,hz)==0);
    c.bypass=0;
    for(int i=0;i<4096;++i){l=.125f;r=-.25f;ts_ferrite_process(&f,&c,&l,&r,1,6,1,NULL);}
    CHECK(l!=.125f && r!=-.25f);
    c.dual=1;c.mode=1;c.bypass=1;c.bypass_bands[0][0]=4;c.bypass_bands[0][1]=8;c.bypass_bands[1][0]=16;c.bypass_bands[1][1]=128;
    FILE *fp=tmpfile();CHECK(fp && ts_ferrite_write(fp,"Ferrite",&c));rewind(fp);char line[4096];
    CHECK(fgets(line,sizeof(line),fp));fclose(fp);line[strcspn(line,"\n")]=0;
    CHECK(ts_ferrite_read(&d,strchr(line,'=')+1));CHECK(!memcmp(&c,&d,sizeof(c)));
    CHECK(!ts_ferrite_read(&d,"1,1,0,nan,0"));CHECK(!memcmp(&c,&d,sizeof(c)));
    /* A v1 project has no trailing bypass fields; it must load engaged. */
    for(int k=0;k<5;++k)*strrchr(line,',')=0;
    char *old=strchr(line,'=')+1;old[0]='1';CHECK(ts_ferrite_read(&d,old));
    CHECK(!d.bypass && !d.bypass_bands[0][0] && !d.bypass_bands[0][1] && !d.bypass_bands[1][0] && !d.bypass_bands[1][1]);
    CHECK(!memcmp(c.value,d.value,sizeof(c.value)) && !memcmp(c.drive,d.drive,sizeof(c.drive)));
    for(unsigned rate=8000;rate<=192000;rate*=2){ts_ferrite_init(&f,rate);
        for(int i=0;i<100000;++i){
            if(i%64==0){c.mode=(i/64)&1;c.dual=(i/128)&1;c.bypass=(i/512)&1;
                for(int m=0;m<2;++m)for(int ch=0;ch<2;++ch)c.bypass_bands[m][ch]=(unsigned)(i/64+37*m+19*ch)&255u;
                for(int b=0;b<8;++b)for(int ch=0;ch<2;++ch)for(int k=0;k<8;++k)c.value[ch][b][k]=((i/64+b*13+ch*17+k*19)%101)/100.f;}
            l=.1f*sinf(i*.07f);r=-l;ts_ferrite_process(&f,&c,&l,&r,1,0,1,NULL);CHECK(isfinite(l) && isfinite(r) && fabsf(l)<1e5f && fabsf(r)<1e5f);
        }
    }
    puts("Ferrite response, stereo, codec and edit tests passed");return 0;
}
