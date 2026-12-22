#!/usr/bin/perl
# 1.26.0: SUBSTITUÍDO por src/gerador (C++): o Dev Menu monta isto ao rodar, a partir do jogo de quem instalou. Fica como referência.
# golias_patch.pl <byron_bay_campaign_slots.xml original (BXML)> <saida.h>
# Gera, na hora de compilar e a partir da copia do jogo do proprio usuario, as versoes do arquivo das vagas de Byron Bay:
#   kByronBaySlots          slot_17 (Golias, colecoes 208/209) exigindo o festival no nivel 1 em vez do 5 (muda UM byte)
#   kByronBaySlotsAsfalto   o mesmo + slot_18 nova: Golias (Asfalto), colecoes 92501 (exibicao) / 92502 (campeonato), nivel 1
#   kByronBaySlotsSoAsfalto slot_17 como no jogo (nivel 5) + slot_18
# A slot_18 e uma copia da slot_17 com outro id e outras colecoes. O arquivo e reescrito a partir da arvore lida, e a
# reescrita sem mudancas confere byte a byte com o original. Confere tudo e falha se o arquivo nao for o esperado.
use strict; use warnings;
my ($in, $out) = @ARGV; die "uso: golias_patch.pl <xml> <saida.h>\n" unless $out;
open my $h, '<:raw', $in or die "$in: $!"; local $/; my $d = <$h>; close $h;
die "nao e BXML\n" unless substr($d, 0, 4) eq 'BXML' && ord(substr($d, 4, 1)) == 2;
my ($n, $slen) = unpack('V2', substr($d, 5, 8)); my $p = 13; my @s;
for my $i (0 .. $n - 1) { my $l = unpack('v', substr($d, $p, 2)); push @s, substr($d, $p + 2, $l); $p += 2 + $l; }
die "tamanho da tabela de strings inesperado\n" unless $p - 13 == $slen;
die "tabela de strings grande demais para indice de 1 byte\n" if $n > 250;
sub byte { my $v = ord substr($d, $p, 1); $p++; $v }
sub node { my $fl = byte(); my $tag = $s[byte()]; my $na = ($fl & 2) ? byte() : 0; my @a;
  for (1 .. $na) { my $k = $s[byte()]; my $v = $s[byte()]; push @a, [$k, $v]; }
  my @c; if ($fl & 4) { my $nc = unpack('v', substr($d, $p, 2)); $p += 2; push @c, node() for 1 .. $nc; }
  return { fl => $fl, tag => $tag, a => \@a, c => \@c }; }
my @roots; my $nr = byte(); push @roots, node() for 1 .. $nr;
die "sobraram bytes: formato inesperado\n" unless $p == length $d;

# reescrita: mesma tabela de strings (as novas vao no fim), mesma ordem
sub build { my ($strs, @r) = @_; my %ix; $ix{$strs->[$_]} //= $_ for 0 .. $#$strs;
  my $ix = sub { my $t = shift; die "string sem indice: $t\n" unless defined $ix{$t}; chr $ix{$t} };
  my $enc; $enc = sub { my $x = shift; my $b = chr($x->{fl}) . $ix->($x->{tag});
    if ($x->{fl} & 2) { $b .= chr(scalar @{ $x->{a} }); $b .= $ix->($_->[0]) . $ix->($_->[1]) for @{ $x->{a} }; }
    if ($x->{fl} & 4) { $b .= pack('v', scalar @{ $x->{c} }); $b .= $enc->($_) for @{ $x->{c} }; }
    $b };
  my $st = join '', map { pack('v', length $_) . $_ } @$strs;
  return 'BXML' . chr(2) . pack('V2', scalar @$strs, length $st) . $st . chr(scalar @r) . join('', map { $enc->($_) } @r); }
die "reescrita sem mudancas difere do original\n" unless build(\@s, @roots) eq $d;

use Storable qw(dclone);
die "esperava 1 grupo raiz byron_bay_campaign_slots\n" unless @roots == 1 && $roots[0]{tag} eq 'entity_group';
sub attr { my ($x, $k) = @_; for (@{ $x->{a} }) { return $_->[1] if $_->[0] eq $k } undef }
sub find_slot { my ($r, $id) = @_; my @m = grep { $_->{tag} eq 'entity' && (attr($_, 'id') // '') eq $id } @{ $r->{c} }; @m }
sub prop { my ($x, $comp, $id) = @_; my @m = grep { $_->{tag} eq 'property' && (attr($_, 'component') // '') eq $comp && (attr($_, 'id') // '') eq $id } @{ $x->{c} };
  die "propriedade $comp.$id: " . scalar(@m) . " encontradas\n" unless @m == 1; $m[0] }
sub setv { my ($x, $v) = @_; for (@{ $x->{a} }) { if ($_->[0] eq 'value') { $_->[1] = $v; return } } die "sem value\n" }
my @g = find_slot($roots[0], 'slot_17'); die "slot_17 nao encontrada (ou repetida)\n" unless @g == 1;
die "slot_18 ja existe no jogo\n" if find_slot($roots[0], 'slot_18');
my $s17 = $g[0];
die "slot_17 nao e a da Golias (colecoes 208/209, nivel 5)\n" unless attr(prop($s17, 'template_race_exhibition', 'CareerRaceCollectionId'), 'value') eq '208'
  && attr(prop($s17, 'template_race_collection', 'CareerRaceCollectionId'), 'value') eq '209'
  && attr(prop($s17, 'festival_site_requirements', 'Level'), 'value') eq '5' && @{ $s17->{c} } == 3;

my @s2 = (@s, grep { my $t = $_; !grep { $_ eq $t } @s } ('1', 'slot_18', '92501', '92502'));
sub with_asphalt { my ($r) = @_; my $x = dclone($r); my ($o17) = find_slot($x, 'slot_17'); my $n18 = dclone($o17);
  for (@{ $n18->{a} }) { $_->[1] = 'slot_18' if $_->[0] eq 'id' }
  setv(prop($n18, 'festival_site_requirements', 'Level'), '1');
  setv(prop($n18, 'template_race_exhibition', 'CareerRaceCollectionId'), '92501');
  setv(prop($n18, 'template_race_collection', 'CareerRaceCollectionId'), '92502');
  push @{ $x->{c} }, $n18; $x }
my $lvl1 = dclone($roots[0]); setv(prop((find_slot($lvl1, 'slot_17'))[0], 'festival_site_requirements', 'Level'), '1');
my %v = (kByronBaySlots => build(\@s, $lvl1), kByronBaySlotsAsfalto => build(\@s2, with_asphalt($lvl1)),
         kByronBaySlotsSoAsfalto => build(\@s2, with_asphalt($roots[0])));

open my $o, '>', $out or die "$out: $!";
print $o "// Gerado por tools/golias_patch.pl a partir da copia do jogo do usuario. Nao distribuir.\n#pragma once\n";
for my $name (sort keys %v) {
  print $o "static const unsigned char ${name}[] = {\n";
  my @b = unpack('C*', $v{$name}); while (my @l = splice(@b, 0, 20)) { print $o '    ', join(', ', map { sprintf '0x%02X', $_ } @l), ",\n"; }
  print $o "};\n"; }
close $o;
printf STDERR "ok: vagas de Byron Bay (%s)\n", join(', ', map { "$_ " . length($v{$_}) . " bytes" } sort keys %v);
