/* slot. advance's shelf on the EverDrive GBA Mini. GPL-3.0-or-later.
   Adapted from platform/everdrive-pro/main.c. The Mini has no MCU: files go
   through FatFs, and PSRAM is written directly with 16-bit DMA. */
#include <gba.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "fatfs/ff.h"
#include "savesd.h"
#include "rtc.h"
#include "cart/cart.h"
#include "mini.h"
extern FATFS mini_volume;

/* The shared renderer uses this name for the EverDrive layout (four shelves,
   Chunky default, PSRAM map below 8 MiB); the Mini follows the same layout. */
#define SLOT_EVERDRIVE_PRO 1
#define MAX_files 512
#define MAX_path_len 256
#define MAX_pReadCache_size 0x20000
#define LAUNCHER_FILE_LIST_PSRAM_ADDRESS 0x087A0000u
#define LAUNCHER_VIEW_LIST 0
#define SD_list 0
#define VideoBuffer ((u16*)0x06000000)
typedef struct {char filename[100];unsigned filesize;} FM_FILE_FS;
_Static_assert(LAUNCHER_FILE_LIST_PSRAM_ADDRESS+MAX_files*sizeof(FM_FILE_FS)<=0x08800000u,"File list too large");
#define pFilename_buffer ((FM_FILE_FS*)LAUNCHER_FILE_LIST_PSRAM_ADDRESS)
static FM_FILE_FS pFilename_temp;
/* One 128 KiB buffer serves the frame/staging RAM and, at boot and launch,
   the cartridge save. The two uses never overlap in time. */
_Static_assert(SAVE_BUF_MAX==MAX_pReadCache_size,"Shared buffer size");
#define pReadCache savesd_buf
static signed char g_ui_audio_buffer[8192] EWRAM_BSS __attribute__((aligned(4)));
static char currentpath[256] EWRAM_BSS;
static unsigned folder_total,game_total_SD,recents_view_active,launcher_active_page;
static unsigned gl_show_Thumbnail,launcher_carousel_animations,launcher_sounds_enabled=1,slot_loading_dark;
static unsigned gl_reset_on=1,gl_rts_on,gl_sleep_on,gl_boot_mode_pref;
static FIL gfile EWRAM_BSS;
static DIR dir EWRAM_BSS;
static FILINFO fileinfo EWRAM_BSS;
/* Every path given to FatFs is absolute; its RPATH support is off. */
static FRESULT mini_chdir(const char *path){(void)path;return FR_OK;}
#define f_chdir mini_chdir
static void delay(unsigned ticks){while(ticks--)__asm__ volatile("nop");}
#include "slot_audio_driver.h"

void mini_audio_idle(void)
{
    if(!g_ui_audio_active)return;
    UIAudio_WaitForCurrentClip(90);
    UIAudio_Stop();
}

static void SetPSRampage(unsigned page){(void)page;}
static void Launcher_StoreFileRecord(unsigned index,const char *name,unsigned size)
{
    FM_FILE_FS *records=(FM_FILE_FS*)pReadCache;
    memset(&pFilename_temp,0,sizeof(pFilename_temp));
    size_t length=strlen(name);
    if(length>=sizeof(pFilename_temp.filename))return;
    memcpy(pFilename_temp.filename,name,length+1);
    pFilename_temp.filesize=size;
    memcpy(&records[index],&pFilename_temp,sizeof(pFilename_temp));
}
static void Sort_file(unsigned count)
{
    unsigned gap,i,j;
    FM_FILE_FS *records=(FM_FILE_FS*)pReadCache;
    FM_FILE_FS item,probe;
    /* The framebuffer is scratch while the already-presented blank shelf is
       scanned. Sort locally, then transfer once instead of one MCU command
       for every comparison/move in a large library. */
    for(gap=count/2;gap;gap/=2)for(i=gap;i<count;i++){
        memcpy(&item,&records[i],sizeof(item));
        for(j=i;j>=gap;j-=gap){
            memcpy(&probe,&records[j-gap],sizeof(probe));
            if(strcasecmp(probe.filename,item.filename)<=0)break;
            memcpy(&records[j],&probe,sizeof(probe));
        }
        memcpy(&records[j],&item,sizeof(item));
    }
    if(count)dmaCopy(records,pFilename_buffer,count*sizeof(*records));
}
#define UNBCD(x) (((x)&15)+(((x)>>4)*10))
#define TOBCD(x) ((((x)/10)<<4)|((x)%10))
/* The clock port replaces ROM at 0x080000C4. Close it after every access so
   that loading a game never writes ROM data into the clock. */
static void rtc_enable(void){}
static void rtc_disenable(void){}
static void rtc_get(unsigned char datetime[7])
{
    rtc_t t;unsigned irq=REG_IME,ok;
    REG_IME=0;ok=rtc_read(&t);cart_set_rtc(0);REG_IME=irq;
    if(!ok){memset(datetime,0xff,7);return;}
    datetime[0]=TOBCD(t.year);datetime[1]=TOBCD(t.month);datetime[2]=TOBCD(t.day);datetime[3]=t.wday;
    datetime[4]=TOBCD(t.hour);datetime[5]=TOBCD(t.min);datetime[6]=TOBCD(t.sec);
}
static void rtc_gettime(unsigned char time[3])
{
    unsigned char now[7];rtc_get(now);memcpy(time,now+4,3);
}
static unsigned SlotMini_SetClock(const unsigned char now[7])
{
    rtc_t t={now[0],now[1],now[2],0,now[4],now[5],now[6]};unsigned irq=REG_IME,ok;
    REG_IME=0;ok=rtc_write(&t);cart_set_rtc(0);REG_IME=irq;return ok;
}

static void wait_btn(void)
{
    unsigned armed=0;
    do{VBlankIntrWait();UIAudio_Update();scanKeys();if(!keysHeld())armed=1;}
    while(!armed || !(keysDown()&(KEY_A|KEY_B)));
}
static void Launcher_BeginLaunchScreen(void){}
static void Launcher_EndLaunchIndicator(void){}
static void Slot_SetAddonOptions(unsigned theme,unsigned hold,unsigned menu)
{(void)theme;(void)hold;(void)menu;}
static unsigned SD_list_MENU(unsigned index,unsigned select,unsigned recent);
static const char *const mini_emulators[]={0,"/GBASYS/emu/gb.gba","/GBASYS/emu/gbc.gba"};
static unsigned SlotEd_EmulatorReady(unsigned platform)
{return !platform || f_stat(mini_emulators[platform],0)==FR_OK;}
#include "frontend.h"

static unsigned SD_list_MENU(unsigned index,unsigned select,unsigned recent)
{
    static char path[256] EWRAM_BSS;const char *error;unsigned platform=Slot_GamePlatform(index);
    (void)select;(void)recent;
    int length=slot_platform==SLOT_FAVOURITES?
        snprintf(path,sizeof(path),"%s",Slot_FavouriteAt(index)->path):
        snprintf(path,sizeof(path),"%s/%s",currentpath,Slot_GameFilename(index));
    if(length<0 || (unsigned)length>=sizeof(path)){
        Slot_Message("Game path is too long","B: return");wait_btn();return 0;
    }
    Slot_FadeBlack();mini_audio_idle();
    REG_BLDCNT=0;REG_BLDY=0;
    mini_careful(1);
    error=platform?mini_launch_emulated(mini_emulators[platform],path):mini_launch_gba(path);
    /* Only reached when nothing was loaded: the menu is still intact. */
    mini_careful(0);
    slot_frame=(uint16_t*)pReadCache;Slot_InvalidateFast();
    Slot_Message("Game did not start",error);wait_btn();
    return 0;
}
static void SlotMini_SaveWarning(const char *title,const char *name,const char *line)
{
    Slot_Background();Slot_Centred(title,52,Slot_Ink());Slot_Centred(name,72,Slot_Ink());
    Slot_Centred(line,92,Slot_Ink());Slot_Centred("A: continue",120,Slot_Ink());Slot_Present();wait_btn();
}
void frontend_main(void)
{
    int dump;
    /* First of all, before anything can touch save memory or the shared
       buffer: store the last game's save on the card. */
    dump=savesd_dump_pending();
    REG_BLDCNT=0xff;REG_BLDY=16;REG_DISPCNT=MODE_3|BG2_ENABLE;
    irqInit();irqSet(IRQ_VBLANK,Slot_VBlank);irqEnable(IRQ_VBLANK);
    UIAudio_Init();
    slot_frame=(uint16_t*)pReadCache;
    if(dump==DUMP_ESCRITURA || dump==DUMP_RENOMBRE || dump==DUMP_DUDOSO || savesd_kreg_warn){
        char name[29];
        snprintf(name,sizeof(name),"%s",savesd_last_dump.name);
        REG_BLDCNT=0;REG_BLDY=0;
        if(dump==DUMP_ESCRITURA || dump==DUMP_RENOMBRE)
            SlotMini_SaveWarning("Last save was not stored",name,"Play only this game next");
        else if(dump==DUMP_DUDOSO)
            SlotMini_SaveWarning("Last save looks unreadable",name,"SD copy was left alone");
        if(savesd_kreg_warn&KWARN_ESCRITURA)
            SlotMini_SaveWarning("Stock save record not updated","registery.dat","Do not switch menus yet");
        REG_BLDCNT=0xff;REG_BLDY=16;
    }
    Slot_BootSplash();
    Slot_Run();
}
