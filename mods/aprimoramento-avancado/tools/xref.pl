#!/usr/bin/perl
# xref.pl — análise estática do forza_durango_release_final.exe (cópia), só leitura.
# Uso: perl xref.pl <exe> <string1> [string2 ...]
# Para cada string ASCII (terminada em NUL) acha o RVA e todas as instruções RIP-relativas na .text que a
# referenciam (lea/mov reg, [rip+disp32] com prefixo REX), e a função que contém cada referência (via .pdata).
use strict; use warnings;
my ($exe, @names) = @ARGV;
die "uso: xref.pl <exe> <string...>\n" unless $exe && @names;
open my $fh, '<:raw', $exe or die "$exe: $!"; local $/; my $img = <$fh>; close $fh;

# ---- cabeçalho PE ----
my $pe = unpack('V', substr($img, 0x3C, 4));
my $nsec = unpack('v', substr($img, $pe + 6, 2));
my $optsz = unpack('v', substr($img, $pe + 20, 2));
my $sec0 = $pe + 24 + $optsz;
my (%sec, @secs);
for my $i (0 .. $nsec - 1) {
  my $o = $sec0 + 40 * $i;
  my $name = unpack('Z8', substr($img, $o, 8));
  my ($vsz, $va, $rsz, $raw) = unpack('V4', substr($img, $o + 8, 16));
  my $s = { name => $name, va => $va, vsz => $vsz, raw => $raw, rsz => $rsz };
  $sec{$name} = $s; push @secs, $s;
}
sub off2rva { my $off = shift; for my $s (@secs) { return $off - $s->{raw} + $s->{va} if $off >= $s->{raw} && $off < $s->{raw} + $s->{rsz} } undef }

# ---- .pdata: início/fim das funções ----
my @fn;
if (my $p = $sec{'.pdata'}) {
  for (my $o = $p->{raw}; $o + 12 <= $p->{raw} + $p->{rsz}; $o += 12) {
    my ($b, $e) = unpack('V2', substr($img, $o, 8)); last unless $b; push @fn, [$b, $e];
  }
}
sub func_of { my $r = shift; my ($lo, $hi) = (0, $#fn);
  while ($lo <= $hi) { my $m = int(($lo + $hi) / 2);
    if ($r < $fn[$m][0]) { $hi = $m - 1 } elsif ($r >= $fn[$m][1]) { $lo = $m + 1 } else { return sprintf('0x%X', $fn[$m][0]) } }
  '?' }

# ---- strings ----
my %want;
for my $n (@names) {
  my $pat = "\0$n\0"; my $pos = 0; my @r;
  while (($pos = index($img, $pat, $pos)) >= 0) { my $rva = off2rva($pos + 1); push @r, $rva if defined $rva; $pos++ }
  $want{$_} = $n for @r;
  printf "%-36s %s\n", $n, @r ? join(' ', map { sprintf('str@0x%X', $_) } @r) : 'NAO ENCONTRADA';
}
exit 0 unless %want;

# ---- varredura da .text ----
my $t = $sec{'.text'}; my $start = $t->{raw}; my $end = $t->{raw} + $t->{rsz} - 7;
my %hits;
for (my $o = $start; $o < $end; $o++) {
  my $b = ord substr($img, $o, 1);
  next unless ($b & 0xF0) == 0x40;              # prefixo REX
  my $op = ord substr($img, $o + 1, 1);
  next unless $op == 0x8D || $op == 0x8B;        # lea / mov
  my $modrm = ord substr($img, $o + 2, 1);
  next unless ($modrm & 0xC7) == 0x05;           # [rip+disp32]
  my $disp = unpack('l<', substr($img, $o + 3, 4));
  my $rva = $o - $t->{raw} + $t->{va};
  my $target = $rva + 7 + $disp;
  push @{ $hits{$want{$target}} }, $rva if exists $want{$target};
}
for my $n (@names) {
  my $h = $hits{$n} or next;
  printf "%-36s %s\n", $n, join(' ', map { sprintf('0x%X(fn %s)', $_, func_of($_)) } @$h);
}
