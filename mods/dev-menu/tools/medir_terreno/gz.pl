# le entradas PGZP e lista cabecalho: indice;tamanho;nome;...
use strict; use Compress::Zlib;
sub openz{my $f=shift; open my $h,'<:raw',$f or die "$f $!"; read $h,my $b,32; my($m,$v,$x,$c,$n,$g)=unpack('a4V5',$b); die $m unless $m eq 'PGZP'&&$v==100&&$g==512; seek $h,32+4*$n,0; read $h,$b,4; die unless unpack('V',$b)==$c; my $t=36+4*$n; $t+=4 if $n%2==0; return {h=>$h,c=>$c,t=>$t}}
sub ent{my($z,$i)=@_; my $h=$z->{h}; my $g=int($i/512); my $T=$z->{g}{$g}; if(!$T){seek $h,$z->{t}+6152*$g,0; read $h,$T,6152; $z->{g}={$g=>$T}} my $base=unpack('Q<',substr($T,0,8)); my($o,$l)=unpack('V2',substr($T,8+12*($i%512),8)); my $c=unpack('V',substr($T,8+12*($i%512)+8,4)); return ($base+$o,$l,$c)}
sub get{my($z,$i,$max)=@_; my($o,$l,$c)=ent($z,$i); return '' unless $l; seek $z->{h},$o,0; my $inf=inflateInit(-WindowBits=>15); my $out=''; my $need=$max&&$max<$l?$max:$l; while(length($out)<$need){read($z->{h},my $b,$max?1024:65536) or last; my($x,$s)=$inf->inflate($b); $out.=$x; last if $s!=Z_OK} return substr($out,0,$need)}
1;
