mkdir -p g
mk(){ sed "s/CODE/\"$2\"/" gs.s > gs_.s; arm-none-eabi-gcc -mcpu=arm7tdmi -mthumb -mthumb-interwork -Os -fno-tree-loop-distribute-patterns -nostdlib -ffreestanding -I../common -DTITLE="\"$3\"" -DSIG="\"$4\"" -DKIND=$5 -DEB=$6 -DOFF=$7 -DTAG=$8 -DTAILCHECK=$9 -Wl,-Ttext=0x08000000 gs_.s game.c -lgcc -o g.elf && arm-none-eabi-objcopy -O binary g.elf g.bin && python3 - "$1" $9 <<'E'
import sys,struct,random
b=bytearray(open('g.bin','rb').read()); n=int(sys.argv[2]); b+=random.Random(n).randbytes(n-len(b)); b[-4:]=struct.pack('<I',0x12345678)
b[0xBD]=-(0x19+sum(b[0xA0:0xBD]))&255; open(sys.argv[1],'wb').write(b)
E
}
mk "g/Alpha SRAM.gba" TSRM "ALPHA SRAM" SRAM_V113 2 0 16 0x51 1000000
mk "g/Bravo Flash64.gba" TF64 "BRAVO FLASH64" FLASH512_V131 3 0 32 0x52 2097152
mk "g/Charlie Flash128.gba" TF1M "CHARLIE FLASH128" FLASH1M_V103 4 0 70000 0x53 4194304
mk "g/Echo 32MB.gba" TBIG "ECHO 32MB" SRAM_V113 2 0 16 0x55 33554432
