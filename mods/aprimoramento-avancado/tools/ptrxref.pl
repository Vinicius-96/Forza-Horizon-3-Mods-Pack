#!/usr/bin/perl
# ptrxref.pl <exe> <string...> : como xref.pl, mas tambem acha ponteiros (qword ImageBase+RVA) para a string em
# qualquer secao e as instrucoes RIP-relativas (lea/mov/cmp com REX) que leem esses ponteiros. So leitura, copia do exe.
use strict; use warnings;
my ($exe, @names) = @ARGV; die "uso\n" unless $exe && @names;
open my $fh, '<:raw', $exe or die; local $/; my $img = <$fh>; close $fh;
my $pe = unpack('V', substr($img, 0x3C, 4)); my $nsec = unpack('v', substr($img, $pe + 6, 2));
my $optsz = unpack('v', substr($img, $pe + 20, 2)); my $base = unpack('Q<', substr($img, $pe + 24 + 24, 8));
my $sec0 = $pe + 24 + $optsz; my (%sec, @secs);
for my $i (0 .. $nsec - 1) { my $o = $sec0 + 40 * $i; my $nm = unpack('Z8', substr($img, $o, 8));
  my ($vsz, $va, $rsz, $raw) = unpack('V4', substr($img, $o + 8, 16));
  my $s = { name => $nm, va => $va, raw => $raw, rsz => $rsz }; $sec{$nm} = $s; push @secs, $s; }
sub off2rva { my $off = shift; for my $s (@secs) { return $off - $s->{raw} + $s->{va} if $off >= $s->{raw} && $off < $s->{raw} + $s->{rsz} } undef }
my @fn; if (my $p = $sec{'.pdata'}) { for (my $o = $p->{raw}; $o + 12 <= $p->{raw} + $p->{rsz}; $o += 12) {
  my ($b, $e) = unpack('V2', substr($img, $o, 8)); last unless $b; push @fn, [$b, $e]; } }
sub func_of { my $r = shift; my ($lo, $hi) = (0, $#fn); while ($lo <= $hi) { my $m = int(($lo + $hi) / 2);
  if ($r < $fn[$m][0]) { $hi = $m - 1 } elsif ($r >= $fn[$m][1]) { $lo = $m + 1 } else { return sprintf('0x%X', $fn[$m][0]) } } '?' }
my %want;   # rva -> label
for my $n (@names) {
  my $pat = "\0$n\0"; my $pos = 0;
  while (($pos = index($img, $pat, $pos)) >= 0) {
    my $rva = off2rva($pos + 1); $pos++; next unless defined $rva;
    $want{$rva} = "$n(str)"; printf "%-34s str@0x%X\n", $n, $rva;
    my $q = pack('Q<', $base + $rva); my $pp = 0;
    while (($pp = index($img, $q, $pp)) >= 0) { my $pr = off2rva($pp); $pp++;
      next unless defined $pr && ($pr % 8) == 0; $want{$pr} = "$n(ptr)"; printf "%-34s ptr@0x%X\n", $n, $pr; }
  }
}
my $t = $sec{'.text'}; my %hits;
for (my $o = $t->{raw}; $o < $t->{raw} + $t->{rsz} - 7; $o++) {
  my $b = ord substr($img, $o, 1); next unless ($b & 0xF0) == 0x40;
  my $op = ord substr($img, $o + 1, 1); next unless $op == 0x8D || $op == 0x8B || $op == 0x3B || $op == 0x39;
  my $m = ord substr($img, $o + 2, 1); next unless ($m & 0xC7) == 0x05;
  my $rva = $o - $t->{raw} + $t->{va}; my $tg = $rva + 7 + unpack('l<', substr($img, $o + 3, 4));
  push @{ $hits{$want{$tg}} }, $rva if exists $want{$tg};
}
for my $k (sort keys %hits) { printf "%-40s %s\n", $k, join(' ', map { sprintf('0x%X(fn %s)', $_, func_of($_)) } @{$hits{$k}}) }
