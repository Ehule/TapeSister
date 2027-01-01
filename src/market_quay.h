/* The same positions are used for collision, the acoustic mix and the plan. */
enum { Q_PRESS=1,Q_HEARTH,Q_DOCK,Q_GALLERY,Q_SQUARE,Q_KITCHEN,Q_SPAN,Q_CLERK,Q_RETURN };
typedef struct {
    int inside,help,hidden,ride,side,place,changed,failed,sky,quiet;
    int notch,aperture,ink,edition,scan,tea,drone;
    int loan,plate;
    float x,z,yaw,pitch,zoom,travel,boat,prompt,street,notice,action;
    char note[82];
    Atlas horizon;
} Quay;
static int quay_room(float x,float z)
{
    if(fabsf(x)<5.4f || fabsf(x)>13.5f)return 0;
    if(fabsf(z-7)<4.2f)return x<0?Q_PRESS:Q_HEARTH;
    if(fabsf(z-39)<4.2f)return x<0?Q_GALLERY:Q_KITCHEN;
    return 0;
}
static int quay_weather(const Quay *q,int clock)
{
    return q->sky?q->sky-1:sky_at(clock);
}
/* Leftmost aperture is read first. The guest editions can be recut in
   memory. Only edits to the home plate go into the preference file. */
static int quay_ink(const Quay *q){return q->loan?q->plate:q->ink;}
enum { Q_SEAT=0x655, Q_FOLD=0x888 }; /* 101010100110 and 000100010001 */
static const char *quay_title(const Quay *q)
{
    if(!q->loan)return "MY PRINT";
    if(q->plate==Q_SEAT)return "A SEAT FOR TWO";
    if(q->plate==Q_FOLD)return "AFTER YOUR FOLD";
    return "VISITING PRINT";
}
static int quay_bit(const Quay *q,int i)
{
    return (quay_ink(q)>>(i%12))&1;
}
