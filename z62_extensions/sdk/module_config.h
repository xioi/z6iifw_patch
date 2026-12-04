/* SPDX-License-Identifier: MIT */
#ifndef Z62_MODULE_CONFIG_H
#define Z62_MODULE_CONFIG_H
#include "menu.h"
#include "user_config.h"

#ifndef Z62_WITH_MODULE_CONFIG
#define Z62_WITH_MODULE_CONFIG 1
#endif
#ifndef Z62_WITH_LOADED_INDICATOR
#define Z62_WITH_LOADED_INDICATOR 1
#endif
#define MODULE_CONFIG_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))
#define Z62_RAW12_CONFIG_KEY 0x5a620100u

#if Z62_RAW12_VIDEO
#include "native_menu.h"
#define MODULE_CONFIG_RAW_MENU_ROW (Z62_WITH_LOADED_INDICATOR ? 1u : 0u)
#endif

#if Z62_WITH_MODULE_CONFIG
static struct z62_menu_storage module_config_menu;
static z62_u32 module_config_installed;
#if Z62_RAW12_VIDEO
static struct z62_native_menu module_config_raw_page;
static z62_u32 module_config_raw_ready;
#if Z62_RAW12_MENU_TEST
static z62_u32 module_config_raw_test_enabled=1;
#endif
#endif
static z62_u32 module_config_task[8];
static unsigned char module_config_descriptor[28];

#if Z62_RAW12_VIDEO
static z62_u32 module_config_raw_enabled(void)
{
#if Z62_RAW12_MENU_TEST
    return module_config_raw_test_enabled;
#else
    return z62_user_config_get(Z62_RAW12_CONFIG_KEY,1u)!=0;
#endif
}

static z62_u32 module_config_raw_value(void)
{
    return module_config_raw_enabled() ? 0xd2u : 0xd1u;
}

static z62_u32 module_config_raw_set(z62_u32 enabled)
{
#if Z62_RAW12_MENU_TEST
    module_config_raw_test_enabled=!!enabled;
    z62_u32 result=Z62_USER_CONFIG_OK;
#else
    z62_u32 result=z62_user_config_set(Z62_RAW12_CONFIG_KEY,!!enabled);
#endif
    return result==Z62_USER_CONFIG_OK ? 0u : result;
}

static z62_u32 module_config_raw_yes(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    z62_u32 result=module_config_raw_set(1);
    if(!result) module_config_menu.rows[MODULE_CONFIG_RAW_MENU_ROW][5]=0xd2u;
    return result;
}

static z62_u32 module_config_raw_no(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    z62_u32 result=module_config_raw_set(0);
    if(!result) module_config_menu.rows[MODULE_CONFIG_RAW_MENU_ROW][5]=0xd1u;
    return result;
}

static const struct z62_native_menu_item module_config_raw_items[]={
    {0x35du,0x2f60u,module_config_raw_yes},
    {0x35eu,0x2f61u,module_config_raw_no}
};

static z62_u32 module_config_open_raw(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    module_config_raw_page.selected=module_config_raw_enabled() ? 0u : 1u;
    return z62_native_menu_show(&module_config_raw_page);
}
#endif

#if !Z62_RAW12_VIDEO || Z62_WITH_LOADED_INDICATOR
static z62_u32 module_config_callback(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}
#endif

static void module_config_worker(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(!module_config_installed) {
#if Z62_RAW12_VIDEO
            if(!module_config_raw_ready &&
               z62_native_menu_prepare(&module_config_raw_page,0,
                                       module_config_raw_items,2)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_raw_ready=1;
#if Z62_WITH_LOADED_INDICATOR
            const struct z62_menu_row rows[2]={
                {"hacked by imjiong",module_config_callback,0xd7},
                {"RAW video recording",module_config_open_raw,module_config_raw_value()}
            };
            const z62_u32 count=2;
#else
            const struct z62_menu_row rows[1]={
                {"RAW video recording",module_config_open_raw,module_config_raw_value()}
            };
            const z62_u32 count=1;
#endif
#else
#if Z62_WITH_LOADED_INDICATOR
            const struct z62_menu_row rows[2]={
                {"hacked by imjiong",module_config_callback,0xd7},
                {"Module config: ready",module_config_callback,0xd7}
            };
            const z62_u32 count=2;
#else
            const struct z62_menu_row rows[1]={{"Module config: ready",module_config_callback,0xd7}};
            const z62_u32 count=1;
#endif
#endif
            if(!z62_menu_prepare_rows(&module_config_menu,rows,count)) {
                z62_menu_publish_rows(&module_config_menu,count);
                module_config_installed=1;
            }
        }
        MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(module_config_installed ? 100u : 10u);
    }
}

static z62_u32 module_config_install(void)
{
#if !Z62_RAW12_MENU_TEST
    z62_user_config_load();
#endif

    const unsigned char *original=(const unsigned char *)MODULE_CONFIG_CALL(0x103d655bu,z62_u32,z62_u32)(0x10005u);
    for(z62_u32 i=0;i<28u;++i) module_config_descriptor[i]=original[i];
    module_config_descriptor[0]=1;
    *(z62_u32 *)(module_config_descriptor+8)=8192;
    *(unsigned short *)(module_config_descriptor+26)=0;
    MODULE_CONFIG_CALL(0x103debc7u,int,void *,void (*)(void *),void *)(module_config_task,module_config_worker,module_config_descriptor);
    if((int)module_config_task[0]<=0) return 1;
    if(MODULE_CONFIG_CALL(0x1035c987u,int,void *)(module_config_task)) return 2;
    return 0;
}
#endif
#endif
