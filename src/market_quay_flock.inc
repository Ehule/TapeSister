/* Twelve pieces of the same print in the air. Each silhouette has a
   folded primary and a second joint. The audio transport carries them,
   so stopping to listen cannot move the frame where the flock hesitates. */
static void quay_flock(Market *m)
{
    float t=atomic_load(&quay_head)/(float)QUAY_RATE;
    int storm=quay_weather(&m->quay,m->player.clock)==SKY_STORM;
    if(storm)t=fminf(42,t)*48/42;
    float orbit=t*.130899694f;
    for(int i=0;i<12;i++){
        if(!quay_bit(&m->quay,i))continue;
        for(int j=0;j<3;j++){
            unsigned n=pattern(i*73+j);
            float theta=orbit*2-i*.037f-j*.053f;
            float x=10.2f*sinf(theta)+j*.51f;
            float z=23+4.27f*cosf(theta)+.23f*(i%4-.5f);
            float y=4.03f+1.08f*sinf(theta+.14f*i)+.083f*(n%25)+.35f*sinf(t*1.308997f+i);
            float vx=cosf(theta),vz=-.43f*sinf(theta);
            float v=.255f/hypotf(vx,vz);
            vx*=v;vz*=v;
            float phase=7.85398163f*t+.54f*i+1.77f*j;
            float w=cosf(phase)*.235f;
            float bank=.116f*sinf(theta);
            Color dark=0x0e142a,light=(i==quay_stripe()?0xe8a660:0x36243c);
            Vec nose={x+vx*.88f,y,z+vz*.88f},tail={x-vx,y-.06f,z-vz};
            for(int s=-1;s<=1;s+=2){
                Vec elbow={x-s*vz*.83f,y+w*.51f+bank*s,z+s*vx*.83f};
                Vec behind={elbow.x-.4f*vx,elbow.y-.07f,elbow.z-.4f*vz};
                Vec tip={x-s*vz*1.49f-vx*.32f,y+w+.145f*cosf(phase-.87f)+bank*1.53f*s,z+s*vx*1.49f-vz*.32f};
                face(m,nose,elbow,behind,tail,dark);
                face(m,elbow,tip,tip,behind,light);
            }
        }
    }
}
