/* SPDX-License-Identifier: GPL-3.0-only */
step_timing_bank_t step_timing_bank;
static unsigned step_timing_count;

static unsigned timing_key(unsigned p,unsigned lane,unsigned step)
{ return (p<<12)|(lane<<7)|step; }

static unsigned timing_find(unsigned key)
{
    unsigned low=0,high=step_timing_count;
    while(low<high){
        unsigned mid=(low+high)/2;
        if((step_timing_bank.entry[mid]>>5)<key)low=mid+1;
        else high=mid;
    }
    return low;
}

int step_timing_get(unsigned p,unsigned lane,unsigned step)
{
    if(!step_timing_count || !step_timing_key_valid(p,lane,step))return 0;
    unsigned key=timing_key(p,lane,step),i=timing_find(key);
    return i<step_timing_count && (step_timing_bank.entry[i]>>5)==key
        ? (int)(step_timing_bank.entry[i]&31u)-11 : 0;
}

int step_timing_set(unsigned p,unsigned lane,unsigned step,int offset)
{
    if(!step_timing_key_valid(p,lane,step) || offset<-10 || offset>10)return 0;
    unsigned key=timing_key(p,lane,step),i=timing_find(key);
    int exists=i<step_timing_count && (step_timing_bank.entry[i]>>5)==key;
    if(!offset){
        if(exists){
            --step_timing_count;
            for(unsigned j=i;j<step_timing_count;j++)step_timing_bank.entry[j]=step_timing_bank.entry[j+1];
            step_timing_bank.entry[step_timing_count]=0;
        }
        return 1;
    }
    if(!exists){
        if(step_timing_count==STEP_TIMING_CAPACITY)return 0;
        for(unsigned j=step_timing_count;j>i;j--)step_timing_bank.entry[j]=step_timing_bank.entry[j-1];
        ++step_timing_count;
    }
    step_timing_bank.entry[i]=(key<<5)|(unsigned)(offset+11);
    return 1;
}

int step_timing_valid(const step_timing_bank_t *bank)
{
    unsigned last=0;
    int ended=0;
    for(unsigned i=0;i<STEP_TIMING_CAPACITY;i++){
        unsigned entry=bank->entry[i],key=entry>>5,offset=entry&31u;
        if(!entry){ended=1;continue;}
        if(ended || (i && key<=last) || !offset || offset==11 || offset>21 ||
           !step_timing_key_valid(key>>12,(key>>7)&31,key&127))return 0;
        last=key;
    }
    return 1;
}

static void step_timing_install(const step_timing_bank_t *bank)
{
    step_timing_bank=*bank;
    step_timing_count=0;
    while(step_timing_count<STEP_TIMING_CAPACITY && bank->entry[step_timing_count]) ++step_timing_count;
}
