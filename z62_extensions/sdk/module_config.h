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

#if Z62_WITH_MODULE_CONFIG
#if !Z62_WITH_PORTRAIT
static struct z62_menu_storage module_config_menu;
static z62_u32 module_config_installed;
static z62_u32 module_config_task[8];
static unsigned char module_config_descriptor[28];
static z62_u32 module_config_callback(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}

static void module_config_worker(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(!module_config_installed) {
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
            if(!z62_menu_prepare_rows(&module_config_menu,rows,count)) {
                z62_menu_publish_rows(&module_config_menu,count);
                module_config_installed=1;
            }
        }
        MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(module_config_installed ? 100u : 10u);
    }
}
#endif

#if !Z62_WITH_PORTRAIT
static z62_u32 module_config_install(void)
{
    z62_user_config_load();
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
#endif
