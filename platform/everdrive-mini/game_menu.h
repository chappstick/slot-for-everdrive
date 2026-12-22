/* Per-game save type and clock, stored in SLOTADV/GAMES (savesd.c). */
static void Slot_CartBack(void)
{
    static const char *const saves[]={"Auto","EEPROM","SRAM","Flash 64K","Flash 128K"};
    static const char *const labels[]={"Game clock","Save type"};
    char path[256];unsigned selected=0,dirty=1,armed=0,i;unsigned char save=0,clock=0;
    if(!Slot_OptionsPath(path))return;
    Slot_CancelArt();savesd_cfg_get(path,&save,&clock);
    while(1){
        unsigned down;
        if(dirty){
            const char *values[2];values[0]=clock?"On":"Auto";values[1]=saves[save];
            Slot_DrawShelf(slot_index[slot_platform],0,0,0);
            Slot_Rect(10,42,220,76,Slot_PanelGround());Slot_Centred("Game options",49,Slot_PanelInk());
            for(i=0;i<2;i++){
                int y=72+i*19;uint16_t ink=Slot_PanelInk();
                if(i==selected){Slot_Rect(17,y-2,206,14,Slot_SelectionGround());ink=Slot_SelectionInk();}
                Slot_Text(labels[i],slot_chunky_font?25:22,y-1,ink);
                Slot_TextRight(values[i],slot_chunky_font?214:218,y-1,ink);
            }
            Slot_Present();dirty=0;
        }
        VBlankIntrWait();UIAudio_Update();scanKeys();down=keysDown();
        if(!armed){if(!keysHeld())armed=1;continue;}
        if(down&KEY_B)return;
        if(down&(KEY_UP|KEY_DOWN)){selected^=1;dirty=1;}
        else if(down&(KEY_A|KEY_LEFT|KEY_RIGHT)){
            unsigned char old_save=save,old_clock=clock;
            if(!selected)clock^=1;else save=(save+(down&KEY_LEFT?4:1))%5;
            unsigned stored;
            mini_careful(1);f_mkdir("/SLOTADV");stored=savesd_cfg_set(path+1,save,clock);mini_careful(0);
            if(!stored){
                save=old_save;clock=old_clock;
                Slot_Message("Options could not be saved","Check card space");wait_btn();
            }
            dirty=1;
        }
    }
}
