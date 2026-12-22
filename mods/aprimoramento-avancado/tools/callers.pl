#!/usr/bin/perl
# callers.pl <exe> <rva...> : acha todos os CALL rel32 (E8) e JMP rel32 (E9) da .text para cada RVA (cópia do exe)
use strict; use warnings; my ($exe,@t)=@ARGV; open my $f,'<:raw',$exe or die; local $/; my $i=<$f>;
my $pe=unpack('V',substr($i,0x3C,4)); my $n=unpack('v',substr($i,$pe+6,2)); my $o0=$pe+24+unpack('v',substr($i,$pe+20,2));
my ($va,$rs,$raw); for my $k(0..$n-1){ my $o=$o0+40*$k; if(unpack('Z8',substr($i,$o,8)) eq '.text'){ (undef,$va,$rs,$raw)=unpack('V4',substr($i,$o+8,16)); } }
my %w=map{hex($_)=>$_}@t; my %h;
for(my $o=$raw;$o<$raw+$rs-5;$o++){ my $b=ord substr($i,$o,1); next unless $b==0xE8||$b==0xE9;
  my $rva=$o-$raw+$va; my $tg=$rva+5+unpack('l<',substr($i,$o+1,4)); push @{$h{$w{$tg}}}, sprintf('%s0x%X',$b==0xE9?'jmp@':'',$rva) if exists $w{$tg}; }
print "$_: ".join(' ',@{$h{$_}||[]})."\n" for @t;
