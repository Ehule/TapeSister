/* One live writer. A KEEP owns the interval [end-count,end) even if the
   controller detaches this ring before the background copy finishes. */
typedef struct {
    size_t capacity, index;
    int rate;
    uint64_t cursor;
    _Atomic uint64_t published;
    _Atomic uint64_t frame[];
} OutHistory;

static OutHistory *history_create(int rate)
{
    if(rate<=0 || rate>96000)return NULL;
    /* Ten seconds of copy headroom beyond the visible five minutes. */
    size_t capacity=(size_t)rate*310;
    OutHistory *h=malloc(sizeof(*h)+capacity*sizeof(h->frame[0]));
    if(!h)return NULL;
    h->capacity=capacity;
    h->rate=rate;
    h->index=h->cursor=0;
    atomic_init(&h->published,0);
    if(!atomic_is_lock_free(&h->published)){free(h);return NULL;}
    /* Touch the pages here, before the device sees the ring. */
    for(size_t i=0;i<capacity;i++)atomic_init(&h->frame[i],0);
    return h;
}

static inline void history_push(OutHistory *h,int rate,TsStereoFrame v)
{
    if(!h || h->rate!=rate)return;
    uint64_t bits;
    _Static_assert(sizeof(v)==sizeof(bits),"stereo float pair");
    memcpy(&bits,&v,sizeof bits);
    atomic_store_explicit(&h->frame[h->index],bits,memory_order_release);
    if(++h->index==h->capacity)h->index=0;
    atomic_store_explicit(&h->published,++h->cursor,memory_order_release);
}

static uint64_t history_end(const OutHistory *h)
{
    return atomic_load_explicit(&h->published,memory_order_acquire);
}

static size_t history_count(const OutHistory *h,uint64_t end,int seconds)
{
    size_t limit=(size_t)h->rate*seconds;
    return end<limit?(size_t)end:limit;
}

static int history_copy(const OutHistory *h,uint64_t end,size_t count,float *dest)
{
    uint64_t first=end-count;
    size_t index=first%h->capacity;
    for(size_t i=0;i<count;) {
        size_t begin=i;
        size_t stop=i+4096<count?i+4096:count;
        for(;i<stop;i++) {
            uint64_t bits=atomic_load_explicit(&h->frame[index],memory_order_acquire);
            memcpy(dest+2*i,&bits,sizeof bits);
            if(++index==h->capacity)index=0;
        }
        /* The next write may already be in flight. A read of a replacement
           pair synchronizes with all earlier cursor publications. Reject a
           delayed copy instead of splicing in frames after the press. */
        if(history_end(h)>=first+begin+h->capacity)return 0;
    }
    return 1;
}
