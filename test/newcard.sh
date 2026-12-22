mkdir -p g; rm -f card.img; truncate -s 600M card.img; mkfs.fat -F 32 -s 8 card.img >/dev/null
export MTOOLS_SKIP_CHECK=1
mmd -i card.img ::GBASYS ::GBASYS/save ::GBASYS/sys ::GBASYS/emu ::Games ::Games/GBA ::Games/GB ::Games/GBC ::SYSTEM ::SYSTEM/SLOT
mcopy -i card.img ../build/GBAOS.gba ::GBASYS/GBAOS.gba
for f in g/*.gba; do mcopy -i card.img "$f" ::Games/GBA/; done
rm -f sram.bin
