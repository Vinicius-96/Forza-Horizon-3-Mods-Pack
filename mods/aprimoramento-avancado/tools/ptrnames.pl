#!/usr/bin/perl
# ptrnames.pl <exe> <rva_ini> <rva_fim> : para cada qword no intervalo que aponta para uma string ASCII, mostra "rva = string"
use strict; use warnings; my ($exe,$a,$b)=@ARGV; open my $f,'<:raw',$exe or die; local $/; my $i=<$f>;
my $pe=unpack('V',substr($i,0x3C,4)); my $n=unpack('v',substr($i,$pe+6,2)); my $base=unpack('Q<',substr($i,$pe+48,8));
my $o0=$pe+24+unpack('v',substr($i,$pe+20,2)); my @s;
for my $k(0..$n-1){ my $o=$o0+40*$k; my($vs,$va,$rs,$raw)=unpack('V4',substr($i,$o+8,16)); push @s,[$va,$rs,$raw]; }
sub r2o { my $r=shift; for(@s){ return $r-$_->[0]+$_->[2] if $r>=$_->[0] && $r<$_->[0]+$_->[1] } undef }
for(my $r=hex $a;$r<hex $b;$r+=8){ my $o=r2o($r); next unless defined $o; my $p=unpack('Q<',substr($i,$o,8))-$base;
  next if $p<0||$p>0x6000000; my $so=r2o($p); next unless defined $so; my $str=unpack('Z80',substr($i,$so,80));
  printf "0x%X = %s\n",$r,$str if $str=~/^[\x20-\x7e]{3,}$/; }
