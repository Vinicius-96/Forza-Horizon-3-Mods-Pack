use strict; require './gz.pl'; my $dir=shift; my $z=openz("$dir/GeoChunk1.minizip");
my @T=([[0.83187211,-0.0055124275,-0.55493999],[-0.014888587,0.99936908,-0.032245558],[0.55476761,0.035086453,0.83126521],[2985.3059,230.50545,1372.9072]]);
sub parse{my $d=shift; my $s=unpack('V',$d); my $p=4+$s+8; my @b=unpack('f<8',substr($d,$p,32)); $p+=32; for(1,2,3){} my @o; my $g='?'; my $last=-1;
 for(my $q=$p;$q+32<=length $d;){ if(substr($d,$q+8,4) eq "\0\0\x80\x80"&&substr($d,$q+28,4) eq "\xff\xff\xff\xff"){ if($q!=$last){ # nome do bloco: antes da contagem
   $g='?'; for my $L(3..90){my $a=$q-4-$L-4; last if $a<0; if(unpack('V',substr($d,$a,4))==$L&&substr($d,$a+4,$L)=~/^[ -~]+$/){$g=substr($d,$a+4,$L);last}}}
   my @u=unpack('v4',substr($d,$q,8)); my @v=map{$b[$_]+($b[$_+4]-$b[$_])*$u[$_]/65535}0..2; push @o,[@v,$g,$u[3]/655]; $q+=32;$last=$q}else{$q++}} return @o}
sub loc{my @p=@_; my($dx,$dz)=($p[0]-4282.852,$p[2]+4696.679); return ($dx*-0.907895+$dz*0.419198,$dx*0.419198+$dz*0.907895)} # lateral, ao longo
for my $e(20160,20161){for(parse(get($z,$e))){my($l,$q)=loc(@$_); printf "%.2f;%.2f;%.2f;cam %s\n",$l,$q,$_->[1],$_->[3]}}
