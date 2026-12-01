/* SPDX-License-Identifier: MIT */
#ifndef Z62_RAW12_COMPRESS_H
#define Z62_RAW12_COMPRESS_H

#if Z62_RAW12_COMPRESS_SINGLE
#ifndef Z62_RAW12_COMPRESS_NATIVE
#define Z62_RAW12_COMPRESS_NATIVE 0
#endif
#ifndef Z62_RAW12_COMPRESS_ASYNC
#define Z62_RAW12_COMPRESS_ASYNC 0
#endif
#define RC_GLOBAL 0xc180963cu
#define RC_MODE0_COMMAND 0x42192c42u
#define RC_MODE0_CONTROL 0x05040017u
#define RC_GUARD 0xa5c12a5au

static z62_u32 raw12_compress_attempted;
static z62_u32 raw12_compress_stage;
#if Z62_RAW12_COMPRESS_NEF_STATIC
static z62_u32 raw12_compress_nef_preset[21]={
    0x00020001,0x000017b0,0x00000fc8,0x00000000,0x00000011,0x00000200,
    0x119c64ac,0x119c659c,0x02313880,0,0,0,0,0x0000000a,0x000000ab,0,
    0xec14f800,0x00002390,0xe7f3d800,0x00002390,0x05040017
};
static z62_u32 raw12_compress_nef_preset_valid=1;
#else
static z62_u32 raw12_compress_nef_preset[21];
static z62_u32 raw12_compress_nef_preset_valid;
#endif
static unsigned char *raw12_compress_input_base;
static z62_u32 raw12_compress_width;
static z62_u32 raw12_compress_height;
static z62_u32 raw12_compress_crop_x;
static z62_u32 raw12_compress_crop_y;
static z62_u32 raw12_compress_error;
static z62_u32 raw12_compress_wait_result;
static z62_u32 raw12_compress_response;
static z62_u32 raw12_compress_length;
static z62_u32 raw12_compress_capacity;
static z62_u32 raw12_compress_output_pitch;
static z62_u32 raw12_compress_input_pitch;
static z62_u32 raw12_compress_guard_offset;
static z62_u32 raw12_compress_ticks;
static z62_u32 raw12_compress_status[3];
static z62_u32 raw12_compress_mmio[4];
static z62_u32 raw12_compress_guard;
static z62_u32 raw12_compress_export_open;
static z62_u32 raw12_compress_export_write;
static z62_u32 raw12_compress_export_close;
static z62_u32 raw12_compress_next_name;
static _Alignas(64) unsigned char raw12_compress_job[0x48];
static _Alignas(64) z62_u32 raw12_compress_object[8];
static z62_u32 raw12_compress_debug[4][138];

__attribute__((unused))
static void raw12_compress_capture_preset(void)
{
#if Z62_RAW12_COMPRESS_NEF_BUFFER
    z62_u32 preset=RH_WORD(RC_GLOBAL+0xc);
    if(!preset) return;
    for(z62_u32 i=0;i<21;++i) raw12_compress_nef_preset[i]=RH_WORD(preset+i*4);
    if(raw12_compress_nef_preset[0x40/4] && raw12_compress_nef_preset[0x48/4])
        raw12_compress_nef_preset_valid=1;
#endif
}

static z62_u32 raw12_compress_allocate(void)
{
    raw12_compress_crop_x=0;
    raw12_compress_crop_y=0;
#if Z62_RAW12_COMPRESS_NEF_SELFTEST
    raw12_compress_width=6064;
    raw12_compress_height=4040;
    raw12_compress_input_pitch=0x2390;
#else
    raw12_compress_width=raw12_single_width;
    raw12_compress_height=raw12_single_height;
#if Z62_RAW12_COMPRESS_CROP1080
    raw12_compress_width=1920;
    raw12_compress_height=1080;
    raw12_compress_crop_x=64;
    raw12_compress_crop_y=28;
#endif
    if(raw12_compress_width>raw12_single_width || raw12_compress_height>raw12_single_height ||
       raw12_compress_crop_x+raw12_compress_width>raw12_single_width ||
       raw12_compress_crop_y+raw12_compress_height>raw12_single_height ||
       (raw12_compress_crop_x&1u) || (raw12_compress_crop_y&1u)) return 0x3003;
    raw12_compress_input_pitch=raw12_single_pitch;
#endif
    raw12_compress_output_pitch=raw12_compress_input_pitch;
    raw12_compress_capacity=raw12_compress_output_pitch*raw12_compress_height;
    raw12_compress_guard_offset=raw12_compress_capacity;
    z62_u32 capacity_limit=8u<<20;
#if Z62_RAW12_COMPRESS_NEF_SELFTEST
    raw12_compress_guard_offset=16u<<20;
    capacity_limit=40u<<20;
#endif
    if(!raw12_compress_capacity || raw12_compress_capacity>capacity_limit ||
       raw12_compress_output_pitch!=raw12_compress_capacity/raw12_compress_height ||
       raw12_compress_output_pitch>0xffffu) return 0x3001;
    raw12_compress_input_base=raw12_single_buffer;
#if Z62_RAW12_COMPRESS_NEF_BUFFER
    if(!raw12_compress_nef_preset_valid) return 0x3006;
    raw12_compress_input_base=(unsigned char *)raw12_compress_nef_preset[0x40/4];
    raw12_dual_allocation=0;
    raw12_dual_buffer=(unsigned char *)raw12_compress_nef_preset[0x48/4];
    if(!raw12_compress_input_base || !raw12_dual_buffer) return 0x3007;
#else
    raw12_dual_allocation=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(raw12_compress_capacity+127u,0);
    if(!raw12_dual_allocation) return 0x3002;
    raw12_dual_buffer=(unsigned char *)(((z62_u32)raw12_dual_allocation+63u)&~63u);
#endif
    z62_u32 source=(z62_u32)raw12_compress_input_base+
        raw12_compress_crop_y*raw12_compress_input_pitch+raw12_compress_crop_x*12u/8u;
    if(source&31u) return 0x3004;
    if((z62_u32)raw12_dual_buffer&63u) return 0x3005;
    for(z62_u32 i=0;i<16;++i)
        RH_WORD((z62_u32)raw12_dual_buffer+raw12_compress_guard_offset+i*4)=RC_GUARD;
    return 0;
}

static void raw12_compress_put16(z62_u32 offset,z62_u32 value)
{
    *(volatile unsigned short *)(raw12_compress_job+offset)=(unsigned short)value;
}

static void raw12_compress_put32(z62_u32 offset,z62_u32 value)
{
    *(volatile z62_u32 *)(raw12_compress_job+offset)=value;
}

static void raw12_compress_prepare_job(void)
{
    static const z62_u32 codes[15]={
        0x3c00,0x3800,0x3000,0x2000,0x1000,0,0x1800,0x2800,
        0x3400,0x3a00,0x3e00,0x3f00,0x3f80,0,0
    };
    static const z62_u32 lengths[15]={5,5,4,3,3,2,3,3,4,5,6,7,7,0,0};
    for(z62_u32 i=0;i<0x48;++i) raw12_compress_job[i]=0;
    raw12_compress_job[0]=1;
#if Z62_RAW12_COMPRESS_NEF_BUFFER
    raw12_compress_job[2]=2;
#else
    raw12_compress_job[2]=1;
#endif
    raw12_compress_job[4]=0;
    raw12_compress_job[5]=0;
    raw12_compress_job[0x31]=0;
    raw12_compress_job[0x32]=0;
    raw12_compress_put32(0x10,0x11);
    raw12_compress_put16(0x06,raw12_compress_width);
    raw12_compress_put16(0x08,raw12_compress_height);
    raw12_compress_put16(0x14,512);
    raw12_compress_put32(0x18,(z62_u32)codes);
    raw12_compress_put32(0x1c,(z62_u32)lengths);
    raw12_compress_put32(0x20,raw12_compress_capacity);
    raw12_compress_put32(0x38,(z62_u32)raw12_compress_input_base+
        raw12_compress_crop_y*raw12_compress_input_pitch+raw12_compress_crop_x*12u/8u);
    raw12_compress_put16(0x3c,raw12_compress_input_pitch);
    raw12_compress_put32(0x40,(z62_u32)raw12_dual_buffer);
    raw12_compress_put16(0x44,raw12_compress_output_pitch);
}

static void raw12_compress_snapshot(z62_u32 index)
{
    for(z62_u32 offset=0;offset<0x200;offset+=4)
        raw12_compress_debug[index][offset/4]=RH_WORD(0x20204000u+offset);
    for(z62_u32 offset=0x400;offset<=0x424;offset+=4)
        raw12_compress_debug[index][128+(offset-0x400)/4]=RH_WORD(0x20204000u+offset);
}

#if Z62_RAW12_COMPRESS_NEF_SELFTEST
static void raw12_compress_fill_constant(void)
{
    for(z62_u32 y=0;y<raw12_compress_height;++y) {
        unsigned char *row=raw12_compress_input_base+y*raw12_compress_input_pitch;
        for(z62_u32 x=0;x<raw12_compress_width/2;++x) {
            row[x*3]=0;
            row[x*3+1]=0x02;
            row[x*3+2]=0x20;
        }
        for(z62_u32 i=raw12_compress_width*3/2;i<raw12_compress_input_pitch;++i) row[i]=0;
    }
}
#endif

__attribute__((unused))
static void raw12_compress_run(void)
{
    z62_u32 saved[10];
    for(z62_u32 i=0;i<10;++i) saved[i]=RH_WORD(RC_GLOBAL+i*4);
    void *context=(void *)RH_WORD(RC_GLOBAL+4);
    raw12_compress_attempted=1;
    raw12_compress_stage=1;
    raw12_compress_error=0;
    raw12_compress_wait_result=0;
    raw12_compress_response=0;
    raw12_compress_length=0;
    raw12_compress_guard=0;
    for(z62_u32 i=0;i<3;++i) raw12_compress_status[i]=0;
    if(!context) {
        raw12_compress_error=0x3101;
        return;
    }
    raw12_compress_prepare_job();
    for(z62_u32 i=0;i<8;++i) raw12_compress_object[i]=0;
    for(z62_u32 i=0;i<16;++i)
        RH_WORD((z62_u32)raw12_dual_buffer+raw12_compress_guard_offset+i*4)=RC_GUARD;
    __asm__ volatile("dmb sy" ::: "memory");
    raw12_compress_stage=2;
    z62_u32 input_bytes=raw12_single_frame_bytes;
#if Z62_RAW12_COMPRESS_NEF_SELFTEST
    raw12_compress_fill_constant();
    input_bytes=raw12_compress_input_pitch*raw12_compress_height;
#else
    if(raw12_compress_input_base!=raw12_single_buffer)
        RH_CALL(0x1035d254,void *,void *,const void *,z62_u32)(raw12_compress_input_base,raw12_single_buffer,raw12_single_frame_bytes);
#endif
    RH_CALL(0x1034bdad,void,void *,z62_u32)(raw12_compress_input_base,input_bytes);
    z62_u32 control=saved[8] ? saved[8] : RC_MODE0_CONTROL;
    RH_WORD(RC_GLOBAL+0x20)=control;
    RH_WORD(RC_GLOBAL+0x24)=RC_MODE0_COMMAND;
    z62_u32 start=RH_WORD(0x04266008u);
    raw12_compress_stage=3;
    RH_CALL(0x103b2557,void,void *)(context);
    raw12_compress_stage=4;
    RH_CALL(0x103b260f,void,void *,const void *)(context,raw12_compress_job);
    raw12_compress_snapshot(0);
    raw12_compress_stage=5;
    RH_CALL(0x103b2869,void,void *,z62_u32)(context,control);
    raw12_compress_stage=6;
    RH_CALL(0x103b25f1,void,void *)(context);
    raw12_compress_snapshot(1);
    RH_CALL(0x103b286f,void,void *)(context);
    raw12_compress_snapshot(2);
    raw12_compress_stage=7;
    for(z62_u32 wait=0;wait<3000;++wait) {
        RH_CALL(0x103b28c1,void,void *,z62_u32 *)(context,raw12_compress_status);
        if(raw12_compress_status[2]) {
            raw12_compress_wait_result=1;
            break;
        }
        RH_CALL(0x103dec95,void,z62_u32)(1);
    }
    raw12_compress_snapshot(3);
    RH_CALL(0x103b25b3,void,void *)(context);
    raw12_compress_stage=8;
    raw12_compress_ticks=RH_WORD(0x04266008u)-start;
    raw12_compress_length=raw12_compress_status[2];
    raw12_compress_mmio[0]=RH_WORD(0x2020402cu);
    raw12_compress_mmio[1]=RH_WORD(0x20204040u);
    raw12_compress_mmio[2]=RH_WORD(0x20204044u);
    raw12_compress_mmio[3]=RH_WORD(0x2020419cu);
    RH_CALL(0x1034bde9,void,void *,z62_u32)(raw12_dual_buffer,raw12_compress_capacity+64u);
    raw12_compress_guard=RH_WORD((z62_u32)raw12_dual_buffer+raw12_compress_guard_offset);
    if(!raw12_compress_wait_result) raw12_compress_error=0x3102;
    else if(!raw12_compress_length) raw12_compress_error=0x3103;
    else if(raw12_compress_length>raw12_compress_capacity) raw12_compress_error=0x3104;
    else if(raw12_compress_guard!=RC_GUARD) raw12_compress_error=0x3105;
    for(z62_u32 i=0;i<10;++i) RH_WORD(RC_GLOBAL+i*4)=saved[i];
    raw12_compress_stage=9;
}

#if Z62_RAW12_COMPRESS_NATIVE
/* Submit the job through the stock firmware wrapper at 0x103b79e8 instead of
 * driving the RAW block directly. The wrapper runs the native preset->job
 * conversion (0x103b784a), acquires/releases the shared resource, waits for
 * completion (0x103b7734) and invokes our callback, mirroring how the Z7II
 * movie_raw plugin hands work to the stock NEF path. The 27-word preset uses
 * the same layout as the captured native 12bit NEF job; completion words are
 * written back at desc[22..26]. On the real camera the output length is
 * desc[25] (0x20204198) and desc[26] (0x2020419c) is the pixel count. */
#define RC_NATIVE_SUBMIT 0x103b79e9u
#define RC_NATIVE_OPCODE 0x42192c42u
/* Stock client-side NEF queue API (Z7II movie_raw 0x103b57bc equivalent):
 * 0x103b7bc0 posts (queue=0xc1d52d34, request) so the native NEF task runs the
 * job and then invokes request+0x0c. The semaphore at RC_GLOBAL+0x14 is the
 * NEF lock; 0x1035d1d6/0x1035d1ba take/release it. */
#define RC_NEF_POST 0x103b7bc1u
#define RC_NEF_QUEUE 0xc1d52d34u
#define RC_NEF_LOCK 0xc1809650u
#define RC_NEF_SEM_TAKE 0x1035d1d7u
#define RC_NEF_SEM_GIVE 0x1035d1bbu

static z62_u32 raw12_native_complete;
static z62_u32 raw12_native_code;
static _Alignas(64) z62_u32 raw12_native_desc[27];
static _Alignas(64) z62_u32 raw12_native_request[7];

static void raw12_native_callback(z62_u32 code,z62_u32 context)
{
    (void)context;
    raw12_native_code=code;
    raw12_native_complete=1;
}

#if Z62_RAW12_COMPRESS_ASYNC
static z62_u32 raw12_native_submit_async(void)
{
    if((int)RH_WORD(RC_NEF_QUEUE+0x20u)<=0) return 0x3106;
    if(!RH_CALL(RC_NEF_SEM_TAKE,int,z62_u32)(RC_NEF_LOCK)) return 0x3107;
    RH_CALL(RC_NEF_POST,void,void *)(raw12_native_request);
    for(z62_u32 wait=0;wait<3000;++wait) {
        if(raw12_native_complete) break;
        RH_CALL(0x103dec95,void,z62_u32)(1);
    }
    RH_CALL(RC_NEF_SEM_GIVE,void,z62_u32)(RC_NEF_LOCK);
    return 0;
}
#endif

static void raw12_compress_run_native(void)
{
    static const z62_u32 codes[15]={
        0x3c00,0x3800,0x3000,0x2000,0x1000,0,0x1800,0x2800,
        0x3400,0x3a00,0x3e00,0x3f00,0x3f80,0,0
    };
    static const z62_u32 lengths[15]={5,5,4,3,3,2,3,3,4,5,6,7,7,0,0};
    z62_u32 saved[10];
    for(z62_u32 i=0;i<10;++i) saved[i]=RH_WORD(RC_GLOBAL+i*4);
    void *context=(void *)RH_WORD(RC_GLOBAL+4);
    raw12_compress_attempted=1;
    raw12_compress_stage=1;
    raw12_compress_error=0;
    raw12_compress_wait_result=0;
    raw12_compress_response=0;
    raw12_compress_length=0;
    raw12_compress_guard=0;
    raw12_native_complete=0;
    raw12_native_code=0;
    for(z62_u32 i=0;i<3;++i) raw12_compress_status[i]=0;
    for(z62_u32 i=0;i<27;++i) raw12_native_desc[i]=0;
    if(!context) {
        raw12_compress_error=0x3101;
        return;
    }
    z62_u32 input_bytes=raw12_single_frame_bytes;
#if Z62_RAW12_COMPRESS_NEF_SELFTEST
    raw12_compress_fill_constant();
    input_bytes=raw12_compress_input_pitch*raw12_compress_height;
#else
    if(raw12_compress_input_base!=raw12_single_buffer)
        RH_CALL(0x1035d254,void *,void *,const void *,z62_u32)(raw12_compress_input_base,raw12_single_buffer,raw12_single_frame_bytes);
#endif
    RH_CALL(0x1034bdad,void,void *,z62_u32)(raw12_compress_input_base,input_bytes);
    z62_u32 source=(z62_u32)raw12_compress_input_base+
        raw12_compress_crop_y*raw12_compress_input_pitch+raw12_compress_crop_x*12u/8u;
    for(z62_u32 i=0;i<16;++i)
        RH_WORD((z62_u32)raw12_dual_buffer+raw12_compress_guard_offset+i*4)=RC_GUARD;
    raw12_native_desc[0]=0x00020001;
    raw12_native_desc[1]=raw12_compress_width;
    raw12_native_desc[2]=raw12_compress_height;
    raw12_native_desc[4]=0x11;
    raw12_native_desc[5]=0x200;
    raw12_native_desc[6]=(z62_u32)codes;
    raw12_native_desc[7]=(z62_u32)lengths;
    raw12_native_desc[8]=raw12_compress_capacity;
    raw12_native_desc[16]=source;
    raw12_native_desc[17]=raw12_compress_input_pitch;
    raw12_native_desc[18]=(z62_u32)raw12_dual_buffer;
    raw12_native_desc[19]=raw12_compress_output_pitch;
    raw12_native_desc[20]=RC_MODE0_CONTROL;
    for(z62_u32 i=0;i<7;++i) raw12_native_request[i]=0;
    raw12_native_request[3]=(z62_u32)raw12_native_callback;
    raw12_native_request[4]=RC_NATIVE_OPCODE;
    raw12_native_request[5]=(z62_u32)raw12_native_desc;
    raw12_native_request[6]=0;
    __asm__ volatile("dmb sy" ::: "memory");
    raw12_compress_stage=3;
    z62_u32 start=RH_WORD(0x04266008u);
#if Z62_RAW12_COMPRESS_ASYNC
    raw12_compress_error=raw12_native_submit_async();
    if(raw12_compress_error) {
        for(z62_u32 i=0;i<10;++i) RH_WORD(RC_GLOBAL+i*4)=saved[i];
        return;
    }
#else
    RH_CALL(RC_NATIVE_SUBMIT,void,void *)(raw12_native_request);
#endif
    raw12_compress_snapshot(3);
    raw12_compress_stage=8;
    raw12_compress_ticks=RH_WORD(0x04266008u)-start;
    raw12_compress_wait_result=raw12_native_complete;
    raw12_compress_response=raw12_native_code;
    raw12_compress_status[0]=raw12_native_desc[24];
    raw12_compress_status[1]=raw12_native_desc[25];
    raw12_compress_status[2]=raw12_native_desc[26];
    /* Real camera: desc[25] (0x20204198) is the compressed byte length and
     * desc[26] (0x2020419c) is the pixel count. The QEMU model instead reports
     * the length at 0x2020419c, so direct-start used desc[26]; native/async
     * must use desc[25]. Verified on camera: 2,073,600 samples matched. */
    raw12_compress_length=raw12_native_desc[25];
    raw12_compress_mmio[0]=RH_WORD(0x2020402cu);
    raw12_compress_mmio[1]=RH_WORD(0x20204040u);
    raw12_compress_mmio[2]=RH_WORD(0x20204044u);
    raw12_compress_mmio[3]=RH_WORD(0x2020419cu);
    RH_CALL(0x1034bde9,void,void *,z62_u32)(raw12_dual_buffer,raw12_compress_capacity+64u);
    raw12_compress_guard=RH_WORD((z62_u32)raw12_dual_buffer+raw12_compress_guard_offset);
    if(!raw12_compress_wait_result) raw12_compress_error=0x3102;
    else if(!raw12_compress_length) raw12_compress_error=0x3103;
    else if(raw12_compress_length>raw12_compress_capacity) raw12_compress_error=0x3104;
    else if(raw12_compress_guard!=RC_GUARD) raw12_compress_error=0x3105;
    for(z62_u32 i=0;i<10;++i) RH_WORD(RC_GLOBAL+i*4)=saved[i];
    raw12_compress_stage=9;
}
#endif

static int raw12_compress_open_unique(z62_u32 status)
{
    char path[16]={'B',':','\\','R','A','W','C','0','0','0','.','B','I','N',0,0};
    if(status==1) {
        path[3]='C'; path[4]='1'; path[5]='2'; path[6]='S';
    } else if(status==2) {
        path[3]='C'; path[4]='1'; path[5]='2'; path[6]='D';
    }
    z62_u32 start=raw12_compress_next_name;
    for(z62_u32 n=0;n<1000;++n) {
        z62_u32 index=(start+n)%1000u;
        path[7]=(unsigned char)('0'+index/100);
        path[8]=(unsigned char)('0'+index/10%10);
        path[9]=(unsigned char)('0'+index%10);
        for(z62_u32 volume=0;volume<2;++volume) {
            path[0]=volume ? 'A' : 'B';
            if(raw12_export_exists(path)) continue;
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file<0) continue;
            raw12_compress_next_name=index+1;
            return file;
        }
    }
    return -1;
}

static void raw12_compress_write_debug(void)
{
    _Alignas(64) z62_u32 header[16];
    for(z62_u32 i=0;i<16;++i) header[i]=0;
    header[0]=0x44323152u;
    header[1]=1;
    header[2]=raw12_compress_stage;
    header[3]=raw12_compress_error;
    header[4]=raw12_compress_width;
    header[5]=raw12_compress_height;
    header[6]=raw12_compress_crop_x;
    header[7]=raw12_compress_crop_y;
    header[8]=raw12_compress_length;
    header[9]=raw12_compress_ticks;
    header[10]=(z62_u32)raw12_compress_input_base;
    header[11]=(z62_u32)raw12_dual_buffer;
    header[12]=raw12_compress_status[0];
    header[13]=raw12_compress_status[1];
    header[14]=raw12_compress_status[2];
    header[15]=~0x44323152u;
    int file=raw12_compress_open_unique(2);
    if(file<0) return;
    raw12_export_write(file,header,sizeof(header));
    raw12_export_write(file,raw12_compress_debug,sizeof(raw12_compress_debug));
#if Z62_RAW12_COMPRESS_NATIVE
    raw12_export_write(file,raw12_native_desc,sizeof(raw12_native_desc));
    raw12_export_write(file,raw12_native_request,sizeof(raw12_native_request));
#else
    raw12_export_write(file,raw12_compress_job,sizeof(raw12_compress_job));
#endif
    RH_CALL(0x105c1749,z62_u32,int)(file);
}

static void raw12_compress_write_status(void)
{
    _Alignas(64) z62_u32 data[32];
    for(z62_u32 i=0;i<32;++i) data[i]=0;
    data[0]=0x43323152u;
    data[1]=4;
    data[2]=raw12_compress_error;
    data[3]=raw12_compress_wait_result;
    data[4]=raw12_compress_crop_x;
    data[5]=raw12_compress_width;
    data[6]=raw12_compress_height;
    data[7]=raw12_compress_input_pitch;
    data[8]=raw12_compress_output_pitch;
    data[9]=raw12_compress_capacity;
    data[10]=raw12_compress_length;
    data[11]=512;
    data[12]=(z62_u32)raw12_compress_input_base;
    data[13]=(z62_u32)raw12_dual_buffer;
    data[14]=raw12_compress_status[0];
    data[15]=raw12_compress_status[1];
    data[16]=raw12_compress_status[2];
    data[17]=raw12_compress_ticks;
    data[18]=48000000;
    data[19]=raw12_compress_guard;
    data[20]=raw12_compress_mmio[0];
    data[21]=raw12_compress_mmio[1];
    data[22]=raw12_compress_mmio[2];
    data[23]=raw12_compress_mmio[3];
    data[24]=raw12_compress_stage;
    data[25]=raw12_compress_crop_y;
    data[26]=raw12_compress_export_open;
    data[27]=raw12_compress_export_write;
    data[28]=raw12_compress_export_close;
    data[29]=Z62_TARGET;
    data[30]=~0x43323152u;
    data[31]=raw12_single_frame_bytes;
    int file=raw12_compress_open_unique(1);
    raw12_compress_export_open=(z62_u32)file;
    data[26]=(z62_u32)file;
    if(file<0) return;
    raw12_compress_export_write=raw12_export_write(file,data,sizeof(data));
    data[27]=raw12_compress_export_write;
    raw12_compress_export_close=RH_CALL(0x105c1749,z62_u32,int)(file);
    raw12_compress_write_debug();
}

static void raw12_compress_export(void)
{
    if(raw12_compress_error) {
        raw12_compress_write_status();
        return;
    }
    int file=raw12_compress_open_unique(0);
    raw12_compress_export_open=(z62_u32)file;
    if(file<0) {
        raw12_compress_error=0x3201;
        raw12_compress_write_status();
        return;
    }
    raw12_compress_export_write=raw12_export_write(file,raw12_dual_buffer,raw12_compress_length);
    raw12_compress_export_close=RH_CALL(0x105c1749,z62_u32,int)(file);
    if(raw12_compress_export_write) raw12_compress_error=0x3202;
    else if(raw12_compress_export_close) raw12_compress_error=0x3203;
    raw12_compress_write_status();
}

static void raw12_compress_execute_and_export(void)
{
#if Z62_RAW12_COMPRESS_NATIVE
    raw12_compress_run_native();
#else
    raw12_compress_run();
#endif
    raw12_compress_export();
    raw12_export_write_frame();
}
#endif
#endif
