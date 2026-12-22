B=../build/GBAOS.gba; bash newcard.sh; R="./run $B card.img sram.bin"; export MTOOLS_SKIP_CHECK=1
for r in 1 2 3; do i=0; for g in s f c d e x; do k=right:4; [ $r$g = 1s ] && k=-:4; $R -:400 $k -:60 a:4 untilseal:9000 -:90 shot:$g$r 2>&1 | grep -v "sealed\|frames.*bad=0"; done; done
$R -:400 shot:end 2>&1; mdir -b -i card.img ::GBASYS/save ::SLOTADV/MINI; fsck.fat -n card.img | tail -2
python3 sheet.py o.png s1 f1 c1 d1 e1 x1 s2 f2 c2 d2 e2 x2 s3 f3 c3 d3 e3 x3 end
