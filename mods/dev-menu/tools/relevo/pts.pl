# 1.26.0: SUBSTITUÍDO por src/gerador (C++): o Dev Menu monta isto ao rodar, a partir do jogo de quem instalou. Fica como referência.
use strict; my $out=shift; my $pvs=shift; local $/; my(@o,%g,%tag);
for my $f(@ARGV){open F,"<:raw",$f;my $x=<F>;next unless length $x>0x60;my $k=unpack("V",substr($x,0x50,4));next if 0x60+$k*48>length $x;
 for(0..$k-1){my($a,$y,$z)=unpack("f3",substr($x,0x60+48*$_,12));next if $y<=0;push @o,[$a,$y,$z]}}
open F,"<:raw",$pvs;my $x=<F>;my $n=unpack("V",$x);my @p;
for(0..$n-1){my $r=substr($x,4+16*$_,16);my $t=substr($r,12,4);$tag{unpack("H8",$t)." $t"}++;push @p,[unpack("f3",$r),$t]}
print "pvs $n; sobra ",length($x)-4-16*$n,"\n";my $c=0;for(sort{$tag{$b}<=>$tag{$a}}keys %tag){print "$_ $tag{$_}\n";last if ++$c>8}
push @{$g{int($_->[0]/10+2000).",".int($_->[2]/10+2000)}},$_ for @o;
my %d;for my $p(@p){my $l=$g{int($p->[0]/10+2000).",".int($p->[2]/10+2000)} or next;my($b,$q)=(1e9);for(@$l){my $e=($_->[0]-$p->[0])**2+($_->[2]-$p->[2])**2;if($e<$b){$b=$e;$q=$_}}push @{$d{$p->[3]}},$p->[1]-$q->[1] if $b<9}
for(sort keys %d){my @s=sort{$a<=>$b}@{$d{$_}};printf "dif %s n=%d p5 %.2f p25 %.2f med %.2f p75 %.2f p95 %.2f\n",unpack("H8",$_),scalar @s,@s[map{int($#s*$_)}.05,.25,.5,.75,.95]}
my(%c,%lo,%hi);for(@p,@o){my $t=int(($_->[0]+10000)/2500).",".int(($_->[2]+10000)/2500);$c{$t}{int($_->[0]/50+1000).",".int($_->[2]/50+1000)}=1;$lo{$t}=$_->[1] if !defined $lo{$t}||$_->[1]<$lo{$t};$hi{$t}=$_->[1] if !defined $hi{$t}||$_->[1]>$hi{$t}}
for(sort keys %c){printf "tile x,z %s celulas50m %d/2500 y %.0f..%.0f\n",$_,scalar keys %{$c{$_}},$lo{$_},$hi{$_}}
open O,">:raw",$out;for(@o){print O pack("f3V",@$_,0)}for(@p){print O pack("f3V",@$_[0..2],1)}
