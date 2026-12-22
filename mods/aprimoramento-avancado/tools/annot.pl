#!/usr/bin/perl
# annot.pl <names.txt> <asm> : troca "# 0x1445866c0" pelos nomes conhecidos (ptr) e marca chamadas aos setters de tile
use strict; use warnings; my ($nf,$af)=@ARGV; my %n;
open my $f,'<',$nf or die; while(<$f>){ $n{lc sprintf('0x%x',hex($1)+0x140000000)}=$2 if /^(0x[0-9A-F]+) = (\S+)/ } close $f;
open my $a,'<',$af or die; while(<$a>){ s/# (0x[0-9a-f]+)/exists $n{$1} ? "# $1 [$n{$1}]" : "# $1"/e;
  s/callq\s+0x1416a4cf0.*/callq SET_STATE_A(page,name,state 0=mostra 1=esconde 2=trava)/; s/callq\s+0x141695b90.*/callq SET_LOCK_B(page,name,motivo)/;
  s/<FmodGainGetDSPDescription[^>]*>//; print } 
