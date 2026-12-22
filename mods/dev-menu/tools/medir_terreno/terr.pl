use strict; require './gz.pl'; my $dir=shift; my $z=openz("$dir/GeoChunk1.minizip");
my @T=([[0.83187211,-0.0055124275,-0.55493999],[-0.014888587,0.99936908,-0.032245558],[0.55476761,0.035086453,0.83126521],[2985.3059,230.50545,1372.9072]]);
sub parse{my $d=shift; my $s=unpack('V',$d); my $p=4+$s+8; my @b=unpack('f<8',substr($d,$p,32)); $p+=32; for(1,2,3){} my @o; my $g='?'; my $last=-1;
 for(my $q=$p;$q+32<=length $d;){ if(substr($d,$q+8,4) eq "\0\0\x80\x80"&&substr($d,$q+28,4) eq "\xff\xff\xff\xff"){ if($q!=$last){ # nome do bloco: antes da contagem
   $g='?'; for my $L(3..90){my $a=$q-4-$L-4; last if $a<0; if(unpack('V',substr($d,$a,4))==$L&&substr($d,$a+4,$L)=~/^[ -~]+$/){$g=substr($d,$a+4,$L);last}}}
   my @u=unpack('v4',substr($d,$q,8)); my @v=map{$b[$_]+($b[$_+4]-$b[$_])*$u[$_]/65535}0..2; push @o,[@v,$g,$u[3]/655]; $q+=32;$last=$q}else{$q++}} return @o}
sub loc{my @p=@_; my($dx,$dz)=($p[0]-4282.852,$p[2]+4696.679); return ($dx*-0.907895+$dz*0.419198,$dx*0.419198+$dz*0.907895)} # lateral, ao longo
open my $o,'>','terr.csv'; my %h; for my $e(47120,20199){for(parse(get($z,$e))){my($l,$a)=loc(@$_); next if abs($l)>60||abs($a)>90; $h{$_->[3]}++; printf $o "%.2f;%.2f;%.2f;%s;%.0f\n",$l,$a,@$_[1,3,4]}} print "$_ $h{$_}\n" for sort keys %h; close $o;
open $o,'>','grid.csv'; my %g; for my $e(36817,8381,8186,12473,8187,8419,8188,63498,8189){local $/; open my $h,'<:raw',"p$e.bin"; for(parse(<$h>)){my @v=@$_; my @w=map{my $j=$_; $T[0][3][$j]+$v[0]*$T[0][0][$j]+$v[1]*$T[0][1][$j]+$v[2]*$T[0][2][$j]}0..2; my($l,$a)=loc(@w); printf $o "%d;%.2f;%.2f;%.2f;%s;%.0f\n",$e,$l,$a,$w[1],@v[3,4]; push @{$g{"$e $v[3]"}},[$l,$a,$w[1]]}}
print "\n"; for(sort keys %g){my @x=@{$g{$_}}; my @l=sort{$a<=>$b}map{$_->[0]}@x; my @a=sort{$a<=>$b}map{$_->[1]}@x; my @y=sort{$a<=>$b}map{$_->[2]}@x; printf "%s n=%d lat %.1f..%.1f long %.1f..%.1f y %.2f..%.2f\n",$_,scalar @x,@l[0,-1],@a[0,-1],@y[0,-1]}
