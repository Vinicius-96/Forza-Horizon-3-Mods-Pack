#!/usr/bin/perl
# bxml.pl <arquivo> : decodifica o XML binario (BXML) do FH3 para texto, so leitura (formato deduzido: docs no fim).
use strict; use warnings;
my $f = shift; open my $h, '<:raw', $f or die "$f: $!"; local $/; my $d = <$h>; close $h;
die "nao e BXML\n" unless substr($d, 0, 4) eq 'BXML';
my $ver = ord substr($d, 4, 1); my ($n, $sz) = unpack('V V', substr($d, 5, 8)); my $p = 13; my @s;
for (1 .. $n) { my $l = unpack('v', substr($d, $p, 2)); push @s, substr($d, $p + 2, $l); $p += 2 + $l; }
my $w = $n > 255 ? 2 : 1;
sub idx { my $v = $w == 1 ? ord(substr($d, $p, 1)) : unpack('v', substr($d, $p, 2)); $p += $w; $v }
sub byte { my $v = ord substr($d, $p, 1); $p++; $v }
sub str { my $i = shift; defined $s[$i] ? $s[$i] : "?$i" }
sub node { my $dep = shift; my $fl = byte(); my $tag = idx(); my $na = ($fl & 2) ? byte() : 0; my @a;
  for (1 .. $na) { my $k = idx(); my $v = idx(); push @a, str($k) . '="' . str($v) . '"'; }
  my $nc = 0; my $x = 0; if ($fl & 4) { $nc = unpack("v", substr($d, $p, 2)); $p += 2; }
  print '  ' x $dep, '<', str($tag), (@a ? ' ' . join(' ', @a) : ''), ($nc ? '>' : '/>'), "\n";
  node($dep + 1) for 1 .. $nc;
  print '  ' x $dep, '</', str($tag), ">\n" if $nc; }
my $roots = byte(); node(0) for 1 .. $roots;
printf STDERR "%s: %d strings, fim em %d de %d bytes%s\n", $f, $n, $p, length($d), $p == length($d) ? ' (ok)' : ' (SOBROU)';
