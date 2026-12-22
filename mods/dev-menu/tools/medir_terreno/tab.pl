# gera grid_altura.h: ajuste de altura (cm) por objeto, na ordem do arquivo; so lado direito
use strict; do './folga_lib.pl'; our @g; my %off=(BarrierInter=>-0.05,blended=>-0.05);
my @ord=(36817,8381,8186,12473,8187,8419,8188,63498,8189); my @out; my ($min,$max)=(0,0); my @chk;
open my $o,'>','grid_altura.h'; print $o "// Gerado por medir_terreno (veja NOTAS, 1.16.1): ajuste de altura em cm, por objeto, na ordem do arquivo.\n// Lado direito da pista assentado no terreno medido; lado esquerdo e portico = 0.\n#pragma once\nconstexpr short kGridDrop[]={\n";
for my $e(@ord){my @x=grep{$_->[0]==$e}@g; my @r; for(@x){my(undef,$l,$q,$y,$n)=@$_; my $dy=0; if($l>5){my $t=(h($l,$q))[0]; if($n=~/EZUP|Tyre|Light/){for my $k([-1.3,0],[1.3,0]){my $u=(h($l+$k->[0],$q))[0]; $t=$u if $u<$t}} $dy=$t-$y+($n=~/Barr|barriers|festival_0/?-0.05:-0.02)} my $c=sprintf '%.0f',$dy*100; $c=0 if $c eq '-0'; $min=$c if $c<$min;$max=$c if $c>$max; push @r,$c; push @chk,[$n,$l,$q,$y+$c/100,$c]} print $o "    ",join(',',@r),",   // $e: ",scalar @r,"\n"}
print $o "    0};  // portico\n"; print "min $min max $max\n"; open $o,'>','chk.csv'; print $o join(';',@$_),"\n" for @chk;
