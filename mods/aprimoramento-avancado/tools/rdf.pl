#!/usr/bin/perl
# rdf.pl <exe> <rva...> : lê floats (4 bytes) nos RVAs dados (cópia do exe, só leitura)
use strict; use warnings; my ($exe,@r)=@ARGV; open my $f,'<:raw',$exe or die; local $/; my $i=<$f>;
my $pe=unpack('V',substr($i,0x3C,4)); my $n=unpack('v',substr($i,$pe+6,2)); my $o0=$pe+24+unpack('v',substr($i,$pe+20,2));
for my $x (@r){ my $rva=hex $x; for my $k(0..$n-1){ my $o=$o0+40*$k; my($vs,$va,$rs,$raw)=unpack('V4',substr($i,$o+8,16));
 if($rva>=$va && $rva<$va+$rs){ printf "0x%X = %g\n",$rva,unpack('f<',substr($i,$raw+$rva-$va,4)); } } }
