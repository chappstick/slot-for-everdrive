mkdir -p g
mk(){ sed "s/CODE/\"$2\"/" gs.s > gs_.s; arm-none-eabi-gcc -mcpu=arm7tdmi -mthumb -mthumb-interwork -Os -fno-tree-loop-distribute-patterns -nostdlib -ffreestanding -I../common -DTITLE="\"$3\"" -DSIG="\"$4\"" -DKIND=$5 -DEB=$6 -DOFF=$7 -DTAG=$8 -DTAILCHECK=$9 -Wl,-Ttext=0x08000000 gs_.s game.c -lgcc -o g.elf && arm-none-eabi-objcopy -O binary g.elf g.bin && python3 - "$1" $9 <<'E'
import sys,struct,random
b=bytearray(open('g.bin','rb').read()); n=int(sys.argv[2]); b+=random.Random(n).randbytes(n-len(b)); b[-4:]=struct.pack('<I',0x12345678)
b[0xBD]=-(0x19+sum(b[0xA0:0xBD]))&255; open(sys.argv[1],'wb').write(b)
E
}
mk "g/Delta Eeprom.gba" TEEP "DELTA EEPROM" EEPROM_V122 1 14 64 0x54 700000; mk "g/Foxtrot Eep512.gba" TEE5 "FOXTROT EEP512" EEPROM_V122 1 6 64 0x56 600000
