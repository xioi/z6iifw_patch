/* SPDX-License-Identifier: MIT */
#ifndef Z62_RAW12_VIDEO_H
#define Z62_RAW12_VIDEO_H

#if Z62_RAW12_VIDEO
/* Continuous RAW video MVP: capture each LiveView frame, submit it to the
 * native NEF task (0x103b7bc1, the path verified on camera for a single frame)
 * and write the compressed frames into a ZRV stream. Two slots let capture and
 * encode overlap. This is a bring-up skeleton: it accepts dropped frames and
 * records their ordinals so the converter can realign, and it is meant to be
 * validated on camera before any DMA/multi-task throughput work. */
#define RV_SLOTS 2
#define RV_FILE_MAGIC 0x3153525au
#define RV_FRAME_MAGIC 0x3152465au
#define RV_END_MAGIC 0x444e455au
#define RV_NEF_POST 0x103b7bc1u
#define RV_NEF_QUEUE 0xc1d52d34u
#define RV_NEF_LOCK 0xc1809650u
#define RV_NEF_SEM_TAKE 0x1035d1d7u
#define RV_NEF_SEM_GIVE 0x1035d1bbu
#define RV_MODE0_CONTROL 0x05040017u
#define RV_OPCODE 0x42192c42u
#define RV_TICK 0x04266008u
/* Native raster DMA task (Z7II movie_raw_raster_copy equivalent): submit a
 * byte-copy descriptor to 0x1038c384 (queue 0xc1d533d8), completion codes
 * 0x42190c41/0x42190c48. Used instead of a CPU memcpy so capture can keep up
 * with the sensor frame rate. */
#define RV_RASTER_POST 0x1038c385u
#define RV_RASTER_QUEUE 0xc1d533d8u
/* Z6II 0x1038c3a0 loads the lock base 0xc180969c and uses base+0x14 as the
 * semaphore; the previous 0xc18096ac guess was wrong. RASTER_MODE was only a
 * guess too, so the readiness check now relies on the queue alone. */
#define RV_RASTER_LOCK 0xc18096b0u
#define RV_RASTER_OPCODE 0x42190c01u
#define RV_RASTER_SUCCESS 0x42190c41u
#define RV_RASTER_FAILURE 0x42190c48u

enum { RV_FREE=0, RV_CAPTURING=1, RV_ENCODING=2, RV_READY=3 };

static unsigned char *rv_input[RV_SLOTS];
static unsigned char *rv_output[RV_SLOTS];
static z62_u32 rv_desc[RV_SLOTS][27];
static z62_u32 rv_request[RV_SLOTS][7];
static z62_u32 rv_complete[RV_SLOTS];
static z62_u32 rv_code[RV_SLOTS];
static z62_u32 rv_length[RV_SLOTS];
static z62_u32 rv_state[RV_SLOTS];
static z62_u32 rv_ordinal[RV_SLOTS];
static z62_u32 rv_start_tick[RV_SLOTS];
static int rv_file;
static z62_u32 rv_open;
static z62_u32 rv_stop_requested;
static z62_u32 rv_capture_slot;
static z62_u32 rv_produced;
static z62_u32 rv_written;
static z62_u32 rv_dropped;
static z62_u32 rv_last_frame;
static z62_u32 rv_error;
static z62_u32 rv_capacity;
static z62_u32 rv_frame_bytes;
static z62_u32 rv_width;
static z62_u32 rv_height;
static z62_u32 rv_input_pitch;
static z62_u32 rv_output_pitch;
static z62_u32 rv_dma_ok;
static z62_u32 rv_dma_fail;
static z62_u32 rv_sample_fail;
static z62_u32 rv_last_rc;
static z62_u32 rv_queue_state;
static z62_u32 rv_dma_ticks;
static z62_u32 rv_encode_ticks;
static z62_u32 rv_write_ticks;
static z62_u32 rv_open_volume;
static z62_u32 rv_open_a_fail;
static z62_u32 rv_file_index;
static z62_u32 rv_slot_ready_wait[RV_SLOTS];
static z62_u32 rv_slot_full_events;
static z62_u32 rv_slot_full_ticks;
static z62_u32 rv_slot_full_max_ticks;
static z62_u32 rv_slot_max_occupied;
static z62_u32 rv_slot_full_active;
static z62_u32 rv_slot_full_last_tick;

static struct {
    unsigned short format,src_pitch,dst_pitch,width,rows,padding;
    z62_u32 source,dest,options[5];
} rv_raster;
static z62_u32 rv_raster_msg[7];
static z62_u32 rv_raster_done;
static unsigned char rv_sample[3][64];
static z62_u32 rv_writer_total_ticks;
static z62_u32 rv_writer_max_ticks;
static z62_u32 rv_writer_frames;
static z62_u32 rv_ready_wait_total;
static z62_u32 rv_ready_wait_max;

static void rv_state_set(z62_u32 slot,z62_u32 state)
{
    rv_state[slot]=state;
}

static void rv_raster_complete(z62_u32 code,z62_u32 context)
{
    (void)context;
    rv_raster_done=(code==RV_RASTER_SUCCESS) ? 1u : 2u;
}

static z62_u32 rv_raster_copy(z62_u32 dest,z62_u32 source,z62_u32 stride,z62_u32 rows)
{
    rv_queue_state=RH_WORD(RV_RASTER_QUEUE+0x20u);
    if((int)rv_queue_state<=0) return 0x3301;
    if(!RH_CALL(RV_NEF_SEM_TAKE,int,z62_u32)(RV_RASTER_LOCK)) return 0x3302;
    rv_raster.format=1;
    rv_raster.src_pitch=rv_raster.dst_pitch=rv_raster.width=(unsigned short)stride;
    rv_raster.rows=(unsigned short)rows;
    rv_raster.padding=0;
    rv_raster.source=source;
    rv_raster.dest=dest;
    for(z62_u32 i=0;i<5;++i) rv_raster.options[i]=0;
    for(z62_u32 i=0;i<7;++i) rv_raster_msg[i]=0;
    rv_raster_msg[3]=(z62_u32)rv_raster_complete;
    rv_raster_msg[4]=RV_RASTER_OPCODE;
    rv_raster_msg[5]=(z62_u32)&rv_raster;
    rv_raster_msg[6]=0;
    rv_raster_done=0;
    __asm__ volatile("dmb sy" ::: "memory");
    z62_u32 start=RH_WORD(RV_TICK);
    RH_CALL(RV_RASTER_POST,void,void *)(rv_raster_msg);
    for(z62_u32 wait=0;wait<3000 && !rv_raster_done;++wait)
        RH_CALL(0x103dec95,void,z62_u32)(1);
    rv_dma_ticks=RH_WORD(RV_TICK)-start;
    RH_CALL(RV_NEF_SEM_GIVE,void,z62_u32)(RV_RASTER_LOCK);
    return rv_raster_done==1u ? 0 : (rv_raster_done==2u ? 0x3303 : 0x3304);
}

static void rv_sample_save(z62_u32 source)
{
    const z62_u32 rows[3]={0,raw12_single_height/2u,raw12_single_height-1u};
    for(z62_u32 i=0;i<3;++i) {
        z62_u32 addr=source+rows[i]*raw12_single_pitch;
        RH_CALL(0x1034bde9,void,void *,z62_u32)((unsigned char *)addr,64);
        for(z62_u32 j=0;j<64;++j) rv_sample[i][j]=RH_BYTE(addr+j);
    }
}

static z62_u32 rv_sample_check(z62_u32 source)
{
    const z62_u32 rows[3]={0,raw12_single_height/2u,raw12_single_height-1u};
    for(z62_u32 i=0;i<3;++i) {
        z62_u32 addr=source+rows[i]*raw12_single_pitch;
        RH_CALL(0x1034bde9,void,void *,z62_u32)((unsigned char *)addr,64);
        for(z62_u32 j=0;j<64;++j) if(RH_BYTE(addr+j)!=rv_sample[i][j]) return 0;
    }
    return 1;
}

static void rv_callback(z62_u32 code,z62_u32 context)
{
    if(context>=RV_SLOTS) return;
    rv_code[context]=code;
    rv_length[context]=rv_desc[context][25];
    rv_encode_ticks=RH_WORD(RV_TICK)-rv_start_tick[context];
    rv_slot_ready_wait[context]=RH_WORD(RV_TICK);
    __asm__ volatile("dmb sy" ::: "memory");
    rv_state_set(context,RV_READY);
    rv_complete[context]=1;
}

static void rv_fill_job(z62_u32 slot,z62_u32 source,z62_u32 ordinal)
{
    static const z62_u32 codes[15]={
        0x3c00,0x3800,0x3000,0x2000,0x1000,0,0x1800,0x2800,
        0x3400,0x3a00,0x3e00,0x3f00,0x3f80,0,0
    };
    static const z62_u32 lengths[15]={5,5,4,3,3,2,3,3,4,5,6,7,7,0,0};
    z62_u32 *d=rv_desc[slot];
    for(z62_u32 i=0;i<27;++i) d[i]=0;
    d[0]=0x00020001;
    d[1]=rv_width;
    d[2]=rv_height;
    d[4]=0x11;
    d[5]=0x200;
    d[6]=(z62_u32)codes;
    d[7]=(z62_u32)lengths;
    d[8]=rv_capacity;
    d[16]=source;
    d[17]=rv_input_pitch;
    d[18]=(z62_u32)rv_output[slot];
    d[19]=rv_output_pitch;
    d[20]=RV_MODE0_CONTROL;
    z62_u32 *r=rv_request[slot];
    for(z62_u32 i=0;i<7;++i) r[i]=0;
    r[3]=(z62_u32)rv_callback;
    r[4]=RV_OPCODE;
    r[5]=(z62_u32)d;
    r[6]=slot;
    rv_ordinal[slot]=ordinal;
    rv_start_tick[slot]=RH_WORD(RV_TICK);
}

static z62_u32 rv_submit(z62_u32 slot)
{
    if((int)RH_WORD(RV_NEF_QUEUE+0x20u)<=0) return 0x3106;
    if(!RH_CALL(RV_NEF_SEM_TAKE,int,z62_u32)(RV_NEF_LOCK)) return 0x3107;
    rv_complete[slot]=0;
    rv_state_set(slot,RV_ENCODING);
    __asm__ volatile("dmb sy" ::: "memory");
    RH_CALL(RV_NEF_POST,void,void *)(rv_request[slot]);
    RH_CALL(RV_NEF_SEM_GIVE,void,z62_u32)(RV_NEF_LOCK);
    return 0;
}

static z62_u32 rv_file_seq;

static int rv_open_unique(void)
{
    /* 2 slots + prefer A: (CFexpress B). Use a monotonic sequence for the file
     * name so back-to-back clips never overwrite each other even if exists()
     * is unreliable on CFexpress. */
    char path[16]={'A',':','\\','Z','6','2','V','0','0','0','.','Z','R','V',0,0};
    rv_open_a_fail=0;
    z62_u32 n=rv_file_seq;
    for(z62_u32 attempt=0;attempt<1000;++attempt,++n) {
        path[7]=(unsigned char)('0'+n/100%10);
        path[8]=(unsigned char)('0'+n/10%10);
        path[9]=(unsigned char)('0'+n%10);
        for(z62_u32 volume=0;volume<2;++volume) {
            path[0]=volume ? 'B' : 'A';
            if(raw12_export_exists(path)) { if(!volume) rv_open_a_fail|=2u; continue; }
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file>=0) { rv_open_volume=volume; rv_file_index=n%1000u; rv_file_seq=n+1; return file; }
            if(!volume) rv_open_a_fail|=1u;
        }
    }
    return -1;
}

static z62_u32 rv_write_header(void)
{
    raw12_write_trace_context(1u,0xffffffffu,0xffffffffu);
    _Alignas(64) z62_u32 header[16];
    for(z62_u32 i=0;i<16;++i) header[i]=0;
    header[0]=RV_FILE_MAGIC;
    header[1]=1;
    header[2]=Z62_TARGET;
    header[3]=64;
    header[4]=raw12_single_width;
    header[5]=raw12_single_height;
    header[6]=raw12_single_pitch;
    header[7]=12;
    header[8]=raw12_single_fps_numerator ? raw12_single_fps_numerator : 25;
    header[9]=raw12_single_fps_denominator ? raw12_single_fps_denominator : 1;
    header[10]=0;
    header[11]=rv_width;
    header[12]=rv_height;
    header[13]=64;
    header[14]=28;
    header[15]=0;
    return raw12_export_write(rv_file,header,sizeof(header));
}

static z62_u32 rv_write_packet(z62_u32 slot)
{
    z62_u32 start=RH_WORD(RV_TICK);
    z62_u32 queued=rv_slot_ready_wait[slot] ? start-rv_slot_ready_wait[slot] : 0;
    rv_ready_wait_total+=queued;
    if(queued>rv_ready_wait_max) rv_ready_wait_max=queued;
    _Alignas(64) z62_u32 packet[16];
    for(z62_u32 i=0;i<16;++i) packet[i]=0;
    packet[0]=RV_FRAME_MAGIC;
    packet[1]=64;
    packet[2]=rv_length[slot];
    packet[3]=rv_ordinal[slot];
    packet[4]=(z62_u32)rv_input[slot];
    packet[5]=rv_start_tick[slot];
    packet[6]=0;
    packet[7]=0;
    RH_CALL(0x1034bde9,void,void *,z62_u32)(rv_output[slot],rv_length[slot]);
    raw12_write_trace_context(2u,rv_ordinal[slot],slot);
    z62_u32 result=raw12_export_write(rv_file,packet,sizeof(packet));
    if(!result) {
        raw12_write_trace_context(3u,rv_ordinal[slot],slot);
        result=raw12_export_write(rv_file,rv_output[slot],rv_length[slot]);
    }
    rv_write_ticks=RH_WORD(RV_TICK)-start;
    rv_slot_ready_wait[slot]=0;
    ++rv_writer_frames;
    rv_writer_total_ticks+=rv_write_ticks;
    if(rv_write_ticks>rv_writer_max_ticks) rv_writer_max_ticks=rv_write_ticks;
    return result;
}

static z62_u32 rv_write_footer(void)
{
    _Alignas(64) z62_u32 footer[16];
    for(z62_u32 i=0;i<16;++i) footer[i]=0;
    footer[0]=RV_END_MAGIC;
    footer[1]=rv_file_index;
    footer[3]=rv_produced;
    footer[4]=rv_written;
    footer[6]=rv_dropped;
    footer[7]=rv_dma_ok;
    footer[8]=rv_dma_fail;
    footer[9]=rv_sample_fail;
    footer[10]=rv_last_rc;
    footer[11]=rv_queue_state;
    footer[12]=rv_dma_ticks;
    footer[13]=rv_encode_ticks;
    footer[14]=rv_write_ticks;
    footer[5]=rv_open_a_fail;
    footer[15]=rv_open_volume;
    _Alignas(64) z62_u32 diag[192];
    for(z62_u32 i=0;i<192;++i) diag[i]=0;
    diag[0]=0x31474452u;
    diag[1]=2;
    diag[2]=RV_SLOTS;
    diag[3]=rv_slot_full_events;
    diag[4]=rv_slot_full_ticks;
    diag[5]=rv_slot_full_max_ticks;
    diag[6]=rv_slot_max_occupied;
    diag[7]=rv_writer_frames;
    diag[8]=rv_ready_wait_total;
    diag[9]=rv_ready_wait_max;
    diag[10]=rv_card_write_calls;
    diag[11]=rv_card_write_bytes;
    diag[12]=rv_card_clean_total_ticks;
    diag[13]=rv_card_clean_max_ticks;
    diag[14]=rv_card_write_total_ticks;
    diag[15]=rv_card_write_max_ticks;
    diag[16]=rv_card_write_failures;
    diag[17]=rv_card_write_buckets[0];
    diag[18]=rv_card_write_buckets[1];
    diag[19]=rv_card_write_buckets[2];
    diag[20]=rv_card_write_buckets[3];
    diag[21]=rv_writer_total_ticks;
    diag[22]=rv_writer_max_ticks;
    diag[23]=rv_error;
    diag[24]=rv_dma_ok;
    diag[25]=rv_dma_fail;
    diag[26]=rv_sample_fail;
    diag[27]=rv_last_rc;
    diag[28]=rv_queue_state;
    diag[29]=rv_dma_ticks;
    diag[30]=rv_encode_ticks;
    diag[31]=rv_write_ticks;
    diag[32]=0x34544752u;
    diag[33]=3;
    diag[34]=rv_write_trace_count;
    diag[35]=rv_write_trace_next;
    z62_u32 trace_start=rv_write_trace_count==12u ? rv_write_trace_next : 0u;
    for(z62_u32 i=0;i<12;++i) {
        z62_u32 source=(trace_start+i)%12u;
        for(z62_u32 field=0;field<9;++field)
            diag[36u+i*9u+field]=rv_write_trace[source][field];
    }
    for(z62_u32 stage=0;stage<5;++stage)
        for(z62_u32 field=0;field<8;++field)
            diag[144u+stage*8u+field]=rv_write_stage_stats[stage][field];
    raw12_write_trace_context(4u,0xffffffffu,0xffffffffu);
    z62_u32 result=raw12_export_write(rv_file,footer,sizeof(footer));
    if(!result) result=raw12_export_write(rv_file,diag,sizeof(diag));
    return result;
}

static void rv_release(void)
{
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        if(rv_input[i]) RH_CALL(0x1034c23f,void,void *)(rv_input[i]);
        if(rv_output[i]) RH_CALL(0x1034c23f,void,void *)(rv_output[i]);
        rv_input[i]=0;
        rv_output[i]=0;
    }
}

static void rv_close(void)
{
    if(rv_open) {
        rv_write_footer();
        RH_CALL(0x105c1749,z62_u32,int)(rv_file);
    }
    rv_open=0;
    rv_file=-1;
    rv_release();
}

static z62_u32 rv_start(void)
{
    rv_error=0;
    rv_produced=0;
    rv_written=0;
    rv_dropped=0;
    rv_dma_ok=0;
    rv_dma_fail=0;
    rv_sample_fail=0;
    rv_last_rc=0;
    rv_capture_slot=0;
    rv_slot_full_events=rv_slot_full_ticks=rv_slot_full_max_ticks=rv_slot_max_occupied=0;
    rv_slot_full_active=0;
    rv_slot_full_last_tick=0;
    rv_writer_total_ticks=rv_writer_max_ticks=rv_writer_frames=0;
    rv_ready_wait_total=rv_ready_wait_max=0;
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        rv_slot_ready_wait[i]=0;
    }
    rv_card_write_calls=rv_card_write_bytes=rv_card_write_total_ticks=0;
    rv_card_write_max_ticks=rv_card_write_failures=0;
    rv_card_clean_total_ticks=rv_card_clean_max_ticks=0;
    rv_write_trace_next=rv_write_trace_count=0;
    rv_file_offset=0;
    raw12_write_trace_context(0u,0xffffffffu,0xffffffffu);
    for(z62_u32 i=0;i<12;++i)
        for(z62_u32 field=0;field<9;++field) rv_write_trace[i][field]=0;
    for(z62_u32 stage=0;stage<5;++stage)
        for(z62_u32 field=0;field<8;++field) rv_write_stage_stats[stage][field]=0;
    for(z62_u32 i=0;i<4;++i) rv_card_write_buckets[i]=0;
    rv_last_frame=raw12_hook_frames;
    rv_width=1920;
    rv_height=1080;
    rv_input_pitch=raw12_single_pitch;
    rv_output_pitch=rv_input_pitch;
    rv_capacity=rv_output_pitch*rv_height;
    rv_frame_bytes=raw12_single_frame_bytes;
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        rv_input[i]=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(rv_frame_bytes+63u,0);
        rv_output[i]=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(rv_capacity+127u,0);
        rv_input[i]=(unsigned char *)(((z62_u32)rv_input[i]+63u)&~63u);
        rv_output[i]=(unsigned char *)(((z62_u32)rv_output[i]+63u)&~63u);
        rv_state[i]=RV_FREE;
        rv_complete[i]=0;
        if(!rv_input[i] || !rv_output[i] || ((z62_u32)rv_output[i]&63u)) {
            rv_release();
            return 0x3002;
        }
    }
    rv_file=rv_open_unique();
    if(rv_file<0) {
        rv_release();
        return 0x3201;
    }
    rv_open=1;
    if(rv_write_header()) {
        rv_close();
        return 0x3202;
    }
    return 0;
}

static void rv_stop(void)
{
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        if(rv_state[i]==RV_ENCODING) {
            for(z62_u32 wait=0;wait<500 && !rv_complete[i];++wait)
                RH_CALL(0x103dec95,void,z62_u32)(1);
        }
        if(rv_state[i]==RV_READY && rv_complete[i]) {
            if(rv_write_packet(i)) rv_error=0x3203;
            else ++rv_written;
            rv_state_set(i,RV_FREE);
        }
    }
    if(rv_slot_full_active) {
        z62_u32 duration=RH_WORD(RV_TICK)-rv_slot_full_last_tick;
        rv_slot_full_ticks+=duration;
        if(duration>rv_slot_full_max_ticks) rv_slot_full_max_ticks=duration;
        rv_slot_full_active=0;
    }
    rv_close();
}

static z62_u32 rv_card_task[8];
static unsigned char rv_card_descriptor[28];

static void rv_card_writer(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(rv_open) {
            for(z62_u32 i=0;i<RV_SLOTS;++i) {
                if(rv_state[i]==RV_READY && rv_complete[i]) {
                    if(rv_write_packet(i)) rv_error=0x3203;
                    else ++rv_written;
                    rv_state_set(i,RV_FREE);
                }
            }
            if(rv_stop_requested) {
                rv_stop();
                rv_stop_requested=0;
            }
        }
        RH_CALL(0x103dec95,void,z62_u32)(1);
    }
}

static void rv_step(void)
{
    if(RH_BYTE(RH_MOVIE_ACTIVE)!=1) {
        if(rv_open) rv_stop_requested=1;
        return;
    }
    if(!rv_open) {
        if(rv_stop_requested) return;
        if(!raw12_single_geometry()) return;
        rv_error=rv_start();
        rv_stop_requested=0;
        return;
    }
    z62_u32 slot=rv_capture_slot;
    if(rv_state[slot]!=RV_FREE) {
        if(!rv_slot_full_active) {
            rv_slot_full_active=1;
            rv_slot_full_last_tick=RH_WORD(RV_TICK);
            ++rv_slot_full_events;
        }
        z62_u32 occupied=0;
        for(z62_u32 i=0;i<RV_SLOTS;++i) if(rv_state[i]!=RV_FREE) ++occupied;
        if(occupied>rv_slot_max_occupied) rv_slot_max_occupied=occupied;
        return;
    }
    if(rv_slot_full_active) {
        z62_u32 duration=RH_WORD(RV_TICK)-rv_slot_full_last_tick;
        rv_slot_full_ticks+=duration;
        if(duration>rv_slot_full_max_ticks) rv_slot_full_max_ticks=duration;
        rv_slot_full_active=0;
    }
    z62_u32 frame=raw12_hook_frames;
    if(frame==rv_last_frame) return;
    rv_state_set(slot,RV_CAPTURING);
    if(frame-rv_last_frame>1u) rv_dropped+=frame-rv_last_frame-1u;
    rv_last_frame=frame;
    z62_u32 source=RH_WORD(0x20380310u);
    if(!raw12_single_ram(source,rv_frame_bytes)) {
        ++rv_dropped;
        rv_state_set(slot,RV_FREE);
        return;
    }
    z62_u32 crop_source=source+28u*rv_input_pitch+64u*12u/8u;
    if(crop_source&31u) {
        ++rv_dropped;
        rv_state_set(slot,RV_FREE);
        return;
    }
    rv_sample_save(source);
    z62_u32 rc=rv_raster_copy((z62_u32)rv_input[slot],source,rv_input_pitch,raw12_single_height);
    if(rc) { ++rv_dma_fail; rv_last_rc=rc; ++rv_dropped; rv_state_set(slot,RV_FREE); return; }
    if(!rv_sample_check(source)) ++rv_sample_fail;
    ++rv_dma_ok;
    rv_fill_job(slot,(z62_u32)rv_input[slot]+28u*rv_input_pitch+64u*12u/8u,rv_produced);
    rv_state_set(slot,RV_ENCODING);
    rv_error=rv_submit(slot);
    if(rv_error) { rv_state_set(slot,RV_FREE); rv_stop(); return; }
    ++rv_produced;
    rv_capture_slot=(slot+1u)%RV_SLOTS;
}
#endif
#endif
