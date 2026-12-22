#!/usr/bin/perl
# 1.26.0: SUBSTITUÍDO por src/gerador (C++): o Dev Menu monta isto ao rodar, a partir do jogo de quem instalou. Fica como referência.
# golias_asfalto.pl <aitracks dir> <saida.owt | saida.h> [<saida.csv>]
# Com saida.h grava um cabeçalho C com kGoliasAsfaltoOwt (a rota nova) e kGoliasAsfaltoNav (cópia da Route2500.nav).
# Monta, a partir da cópia do jogo do próprio usuário, a linha de pista (FTWO) da "Golias (asfalto)": a Golias
# (Route2500) com o trecho na areia da praia do mar (ao norte da largada) trocado pelo asfalto paralelo, que a rota 4004
# do próprio jogo já usa. Nada é inventado: os pontos vêm das duas rotas; só os ~50 m do cruzamento em T no norte
# (onde a 4004 começa) são uma curva ligando as duas.
#   Golias[0 .. S-1]  +  4004[R .. 0] (invertida: a 4004 roda no sentido contrário)  +  curva  +  Golias[N .. fim]
# Confere tudo e falha se os arquivos não forem os esperados.
use strict; use warnings;
my ($dir, $out, $csv) = @ARGV; die "uso: golias_asfalto.pl <aitracks> <saida.owt|saida.h> [<saida.csv>]\n" unless $out;

sub load {
    my $f = shift; open my $h, '<:raw', $f or die "$f: $!"; local $/; my $d = <$h>; close $h;
    die "$f: não é FTWO v3\n" unless substr($d, 0, 4) eq 'FTWO' && unpack('V', substr($d, 4, 4)) == 3;
    my $n = unpack('V', substr($d, 0x50, 4));
    die "$f: tamanho inesperado\n" unless length($d) == 0x60 + $n * 48 + 16 && unpack('V', substr($d, 0x24, 4)) == $n;
    die "$f: final não repete o cabeçalho\n" unless substr($d, -16) eq substr($d, 0, 16);
    my @p = map { [unpack('f4 f4 V4', substr($d, 0x60 + $_ * 48, 48))] } 0 .. $n - 1;
    return ($d, \@p);
}
my ($gd, $g) = load("$dir/Route2500.owt");
my (undef, $r) = load("$dir/Route4004.owt");
die "Route2500 não tem 23018 pontos\n" unless @$g == 23018;
die "Route4004 não tem 5658 pontos\n" unless @$r == 5658;

sub dist { my ($a, $b) = @_; sqrt(($a->[0] - $b->[0])**2 + ($a->[2] - $b->[2])**2) }

# Sul: onde as duas rotas coincidem (conferido: Golias 273 ~ 4004 1370, < 0,5 m)
my ($S, $R) = (273, 1370);
die "emenda sul: as rotas não coincidem\n" unless dist($g->[$S], $r->[$R]) < 1.0;
# Norte (1.13.2): a Route4005 do jogo faz exatamente a curva do T no nosso sentido (vem do sul pelo asfalto e vira para o
# oeste) e depois segue junto da Golias. Usamos os pontos dela (centro, largura e linha reais) desde 4004[K] até 4005[J2],
# que coincide com a Golias; a curva calculada (Bézier) de 1.11-1.13.1 saía do centro da pista.
my (undef, $r5) = load("$dir/Route4005.owt");
die "Route4005 não tem 4087 pontos\n" unless @$r5 == 4087;
# 1.13.4: a troca 4004 -> 4005 fica em 4004[971] ~ 4005[3011] (0,26 m entre os centros), ~2 km antes da largada; antes era
# em 4004[20], perto da largada, onde os centros das duas ficam a ~1 m (a linha dava um degrau ali).
my $K = 971;
my ($J1) = nearest($r5, $r->[$K][0], $r->[$K][2], 2900, 3100);
die "T: 4005 longe da 4004\n" if dist($r5->[$J1], $r->[$K]) > 0.5;
my $J2 = 4080;
my ($N2) = nearest($g, $r5->[$J2][0], $r5->[$J2][2], 1950, 2150);
die "T: 4005 não encontra a Golias\n" if dist($r5->[$J2], $g->[$N2]) > 1.0;
my $N = $N2 + 1;
die "emenda norte inesperada\n" unless dist($r->[0], $g->[1920]) < 50;

my @o = @$g[0 .. $S - 1];
for (my $i = $R; $i >= $K; --$i) {   # invertida: o vetor lateral troca de sinal
    my @q = @{ $r->[$i] }; $q[4] = -$q[4]; $q[5] = -$q[5]; $q[6] = -$q[6]; push @o, \@q;
}
my $E = $#o;                         # último ponto do trecho da 4004 em @o
push @o, map { [@$_] } @$r5[$J1 + 1 .. $J2];
my $T5 = $#o;                        # último ponto da 4005 em @o
my $side = do { my $a = $g->[$N]; my $b = $g->[$N + 1]; (($b->[0] - $a->[0]) * $a->[6] - ($b->[2] - $a->[2]) * $a->[4]) > 0 ? 1 : -1 };
my ($steps, $len) = ($J2 - $J1 + 1, 0); $len += dist($r5->[$_ - 1], $r5->[$_]) for $J1 + 1 .. $J2;
push @o, @$g[$N .. $#$g];

# ---------------------------------------------------------------------------------------------------------------
# 1.13.1: linha de traçado. Cada ponto da .owt tem, no 2º dword do último vec4, um int16 com sinal (|v| até ~28000)
# que é o deslocamento lateral da linha ideal (HIPÓTESE forte: onde a Golias e a 4004 passam na mesma pista em sentidos
# contrários, com vetores laterais opostos, os valores têm sinais opostos: g[194]=22784 x 4004[1450]=-26501,
# g[22967]=-26458 x 4004[1700]=26250, ...). Em 1.13.0 a 4004 entrou invertida com o valor sem trocar de sinal: linha
# espelhada. Agora:
#  - no trecho da 4004 usa a linha da Route4005, que passa ali NO MESMO SENTIDO da Golias (4004[~20..~1040]); fora dela,
#    o valor da 4004 com o sinal trocado (a linha dela, no mesmo lugar da pista); rampa de 50 pontos entre as duas;
#  - antes da emenda sul (Golias[173..272]) a linha da Golias (que já se prepara para descer à praia) passa aos poucos
#    para a da 4004 (sinal trocado; a 4004 coincide com a Golias ali);
#  - 1.13.2: na curva do T a linha é a da própria 4005; depois, rampa até a linha da Golias onde a 4005 já anda junto dela.
# ---------------------------------------------------------------------------------------------------------------
sub sv { my $x = $_[0][9] & 0xFFFF; $x -= 65536 if $x > 32767; $x }
sub setv { my ($p, $v) = @_; $v = int($v + ($v < 0 ? -0.5 : 0.5)); $v = 28000 if $v > 28000; $v = -28000 if $v < -28000;
    die "valor da linha: bits altos inesperados\n" if ($p->[9] & 0xFFFF0000) != 0; $p->[9] = $v & 0xFFFF; }
sub hw { sqrt($_[0][4]**2 + $_[0][6]**2) }
my @val = map { sv($_) } @o;   # alvo por ponto (depois gravado)
{   # Route4005 no trecho da 4004
    my @src; my $cov = 0;
    for my $i ($S .. $E) {
        my $a = $o[$i]; my ($bj, $bd) = (-1, 1e30);
        for my $j (0 .. $#$r5) { my $q = ($r5->[$j][0] - $a->[0])**2 + ($r5->[$j][2] - $a->[2])**2; ($bj, $bd) = ($j, $q) if $q < $bd; }
        my $q = $r5->[$bj];
        my $same = $q->[4] * $a->[4] + $q->[6] * $a->[6] > 0;   # vetor lateral do mesmo lado = mesmo sentido
        $src[$i] = (sqrt($bd) < 2.0 && $same && hw($q) > 1) ? sv($q) * hw($q) / hw($a) : undef; ++$cov if defined $src[$i];
    }
    die "Route4005 quase não cobre o asfalto ($cov pontos)\n" if $cov < 40;
    # peso da 4005: 1 dentro da cobertura, rampa de 50 pontos até as bordas
    my @dist = (1e9) x @o; my $run = 1e9;
    for my $i ($S .. $E) { $run = defined $src[$i] ? $run + 1 : 0; $dist[$i] = $run; }
    $run = 1e9; for (my $i = $E; $i >= $S; --$i) { $run = defined $src[$i] ? $run + 1 : 0; $dist[$i] = $dist[$i] < $run ? $dist[$i] : $run; }
    for my $i ($S .. $E) {
        my $neg = -sv($r->[$R - ($i - $S)]);
        my $w = defined $src[$i] ? ($dist[$i] >= 50 ? 1 : $dist[$i] / 50) : 0;
        $val[$i] = $w * ($src[$i] // 0) + (1 - $w) * $neg;
    }
    printf STDERR "linha: %d de %d pontos do asfalto com a linha da Route4005\n", $cov, $E - $S + 1;
}
{   # emenda sul: Golias[S-100 .. S-1] -> linha da 4004 (sinal trocado) no mesmo lugar
    for my $i ($S - 100 .. $S - 1) {
        my $a = $o[$i]; my ($bj, $bd) = (-1, 1e30);
        for my $j ($R .. ($R + 400 < $#$r ? $R + 400 : $#$r)) { my $q = ($r->[$j][0] - $a->[0])**2 + ($r->[$j][2] - $a->[2])**2; ($bj, $bd) = ($j, $q) if $q < $bd; }
        die sprintf("emenda sul: 4004 longe da Golias no ponto %d (%.1f m)\n", $i, sqrt $bd) if sqrt($bd) > 2.5;
        my $u = ($i - ($S - 100)) / 100; $u = $u * $u * (3 - 2 * $u);
        $val[$i] = (1 - $u) * $val[$i] + $u * (-sv($r->[$bj]));
    }
}
{   # fim da 4005 (ela acaba ~6 pontos depois de J2): onde ela já anda junto da Golias, a linha passa aos poucos para a da Golias
    my $f = undef;
    for my $i ($E + 1 .. $T5) { my ($gi, $gd) = nearest($g, $o[$i][0], $o[$i][2], 1900, 2150); if ($gd < 1.5) { $f = $i; last; } }
    die "T: a 4005 não anda junto da Golias antes de acabar\n" unless defined $f && $T5 - $f >= 20;
    for my $i ($f .. $T5) {
        my ($gi) = nearest($g, $o[$i][0], $o[$i][2], 1900, 2150);
        my $u = ($i - $f + 1) / ($T5 - $f + 2); $u = $u * $u * (3 - 2 * $u);
        $val[$i] = (1 - $u) * $val[$i] + $u * sv($g->[$gi]) * hw($g->[$gi]) / hw($o[$i]);
    }
    printf STDERR "linha: transição 4005 -> Golias em %d pontos\n", $T5 - $f + 1;
}
# ---------------------------------------------------------------------------------------------------------------
# 1.16.2: as emendas acima ainda deixavam quebras (degrau de centro/largura entre as rotas e rampas curtas): a linha fazia
# ziguezague. Agora a linha do trecho trocado inteiro, com folga na Golias dos dois lados, é uma curva só: a de menor
# curvatura dentro da pista (desvio até 0,8 da meia-largura, ou 0,865 na pista larga da Golias: é o que as linhas do jogo usam). Posição no chão =
# centro + valor/32767 * vetor lateral. As pontas (3 pontos) ficam presas à linha original: mesma posição e direção.
# Mínimos quadrados com limites (ADMM, matriz de 5 diagonais); as distâncias entre pontos são refeitas a cada volta.
# ---------------------------------------------------------------------------------------------------------------
sub smooth_line {
    my ($a, $b) = @_; my $m = $b - $a + 1;
    my (@c, @u, @lim, @d);
    for my $k (0 .. $m - 1) { my $p = $o[$a + $k]; my $h = hw($p);
        push @c, [$p->[0], $p->[2]]; push @u, [$p->[4] / $h, $p->[6] / $h]; push @lim, ($h > 6.5 ? 0.865 : 0.8) * $h; push @d, $val[$a + $k] / 32767 * $h; }
    my @fix = @d; my @free = map { $_ >= 3 && $_ < $m - 3 } 0 .. $m - 1;
    my $rho = 1e-3; my (@z, @w); @z = map { my $x = $d[$_]; $x = $lim[$_] if $x > $lim[$_]; $x = -$lim[$_] if $x < -$lim[$_]; $x } 0 .. $m - 1; @w = (0) x $m;
    for my $round (1 .. 4) {
        my @L = map { [$c[$_][0] + $d[$_] * $u[$_][0], $c[$_][1] + $d[$_] * $u[$_][1]] } 0 .. $m - 1;
        my @h = map { sqrt(($L[$_ + 1][0] - $L[$_][0])**2 + ($L[$_ + 1][1] - $L[$_][1])**2) } 0 .. $m - 2;
        my @A = map { [0, 0, 0] } 0 .. $m - 1; my @rhs = (0) x $m;   # A[i][k] = H[i][i+k]
        for my $i (1 .. $m - 2) {
            my ($p, $q) = (1 / $h[$i - 1], 1 / $h[$i]); my $W = 2 / ($h[$i - 1] + $h[$i]); my @f = ($p, -$p - $q, $q);
            for my $x (0, 1) {
                my $k0 = 0; $k0 += $f[$_] * $c[$i - 1 + $_][$x] for 0 .. 2;
                my @j = map { $f[$_] * $u[$i - 1 + $_][$x] } 0 .. 2;
                for my $s (0 .. 2) { $rhs[$i - 1 + $s] -= $W * $j[$s] * $k0; $A[$i - 1 + $s][$_ - $s] += $W * $j[$s] * $j[$_] for $s .. 2; }
            }
        }
        # pontas presas: passam para o lado direito
        for my $i (0 .. $m - 1) { for my $k (1, 2) { my $j = $i + $k; next if $j >= $m;
            if ($free[$i] && !$free[$j]) { $rhs[$i] -= $A[$i][$k] * $fix[$j]; $A[$i][$k] = 0; }
            elsif (!$free[$i] && $free[$j]) { $rhs[$j] -= $A[$i][$k] * $fix[$i]; $A[$i][$k] = 0; }
            elsif (!$free[$i]) { $A[$i][$k] = 0; } } }
        for my $i (0 .. $m - 1) { if ($free[$i]) { $A[$i][0] += $rho } else { $A[$i] = [1, 0, 0]; $rhs[$i] = $fix[$i]; } }
        my (@D, @l1, @l2);   # LDL'
        for my $i (0 .. $m - 1) {
            my $e2 = $i > 1 ? $A[$i - 2][2] / $D[$i - 2] : 0;
            my $e1 = $i > 0 ? ($A[$i - 1][1] - ($i > 1 ? $e2 * $D[$i - 2] * $l1[$i - 1] : 0)) / $D[$i - 1] : 0;
            $D[$i] = $A[$i][0] - ($i > 0 ? $e1 * $e1 * $D[$i - 1] : 0) - ($i > 1 ? $e2 * $e2 * $D[$i - 2] : 0);
            $l1[$i] = $e1; $l2[$i] = $e2; }
        my $res = 0;
        for my $it (1 .. 500) {
            my @y;
            for my $i (0 .. $m - 1) { my $v = $rhs[$i] + ($free[$i] ? $rho * ($z[$i] - $w[$i]) : 0);
                $v -= $l1[$i] * $y[$i - 1] if $i > 0; $v -= $l2[$i] * $y[$i - 2] if $i > 1; $y[$i] = $v; }
            for (my $i = $m - 1; $i >= 0; --$i) { my $v = $y[$i] / $D[$i];
                $v -= $l1[$i + 1] * $d[$i + 1] if $i + 1 < $m; $v -= $l2[$i + 2] * $d[$i + 2] if $i + 2 < $m; $d[$i] = $v; }
            $res = 0;
            for my $i (3 .. $m - 4) { my $v = 1.7 * $d[$i] - 0.7 * $z[$i] + $w[$i]; my $q = $v > $lim[$i] ? $lim[$i] : $v < -$lim[$i] ? -$lim[$i] : $v;
                $w[$i] = $v - $q; $z[$i] = $q; my $e = abs($d[$i] - $q); $res = $e if $e > $res; }
        }
        printf STDERR "linha: volta %d, sobra fora do limite %.3f m\n", $round, $res;
        die "linha: cálculo não convergiu\n" if $round == 4 && $res > 0.05;
    }
    my $mx = 0;
    for my $k (3 .. $m - 4) { my $e = abs($d[$k] - $fix[$k]); $mx = $e if $e > $mx; $val[$a + $k] = $d[$k] * 32767 / hw($o[$a + $k]); }
    printf STDERR "linha: %d pontos refeitos em uma curva só (maior mudança lateral %.1f m)\n", $m - 6, $mx;
}
# 1.16.2: degrau lateral do centro (e da largura) em cada emenda, desfeito aos poucos em 45 pontos de um dos lados.
# $dir = 1: mexe nos pontos depois da emenda; -1: nos de antes. O 1º checkpoint (~45 pontos antes de $T5) não muda.
sub ease_seam {
    my ($b, $dir, $ref, $lo, $hi) = @_;   # $b = primeiro ponto do lado que muda; o outro lado termina em $b-$dir
    # degrau = desvio lateral do outro lado em relação à rota original ($ref) do lado que muda, média de 3 pontos
    my ($off, $w) = (0, 0);
    for my $k (1 .. 3) {
        my $p = $o[$b - $k * $dir]; my ($i) = nearest($ref, $p->[0], $p->[2], $lo, $hi); my $q = $ref->[$i]; my $h = hw($q);
        my $sg = $q->[4] * $p->[4] + $q->[6] * $p->[6] > 0 ? 1 : -1; die "emenda: sentidos diferentes\n" if $sg < 0;
        $off += (($p->[0] - $q->[0]) * $q->[4] + ($p->[2] - $q->[2]) * $q->[6]) / $h / 3; $w += hw($p) / $h / 3;
    }
    die sprintf("emenda %d: degrau de %.2f m\n", $b, $off) if abs($off) > 2;
    for my $k (0 .. 44) {
        my $i = $b + $k * $dir; my $s = 1 - $k / 45; $s = $s * $s * (3 - 2 * $s);
        my @p = @{ $o[$i] }; my $hh = hw(\@p); my @v = ($p[4] / $hh, $p[6] / $hh);
        $p[0] += $v[0] * $off * $s; $p[2] += $v[1] * $off * $s; my $f = 1 + ($w - 1) * $s; $p[$_] *= $f for 4 .. 6;
        $o[$i] = \@p;
    }
    printf STDERR "emenda no ponto %d: centro %.2f m, largura %.2f\n", $b, $off, $w;
}
ease_seam($S - 1, -1, $g, $S - 30, $S + 30);
ease_seam($E + 1, 1, $r5, $J1 - 30, $J1 + 30);
ease_seam($T5 + 1, 1, $g, $N - 30, $N + 30);
smooth_line($S - 130, $T5 + 200);

# grava (cópias: os pontos da Golias são referências compartilhadas com $g)
for my $i (0 .. $#o) { next if $val[$i] == sv($o[$i]); $o[$i] = [@{ $o[$i] }]; setv($o[$i], $val[$i]); }
{ my $mx = 0; for my $i (1 .. $#o) { my $d = abs(sv($o[$i]) - sv($o[$i - 1])); $mx = $d if $d > $mx; }
  my $mg = 0; for my $i (1 .. $#$g) { my $d = abs(sv($g->[$i]) - sv($g->[$i - 1])); $mg = $d if $d > $mg; }
  printf STDERR "linha: maior salto entre pontos vizinhos = %d (na Golias original: %d)\n", $mx, $mg; }

# Conferências: passo entre pontos e lado do vetor contínuos
for my $i (1 .. $#o) {
    my $d = dist($o[$i - 1], $o[$i]);
    die sprintf("salto de %.1f m no ponto %d\n", $d, $i) if $d > 4.0 || $d < 0.3;
    my $a = $o[$i - 1]; my $b = $o[$i];
    my $s = (($b->[0] - $a->[0]) * $a->[6] - ($b->[2] - $a->[2]) * $a->[4]) > 0 ? 1 : -1;
    die "vetor lateral troca de lado no ponto $i\n" if $s != $side;
}

my $n = @o;
my $hdr = substr($gd, 0, 0x60);
substr($hdr, 0x0C, 4) = pack('V', 0x60 + $n * 48 + 16 - 32);
substr($hdr, 0x24, 4) = pack('V', $n);
substr($hdr, 0x50, 4) = pack('V', $n);
substr($hdr, 0x08, 4) = pack('V', unpack('V', substr($gd, 8, 4)) ^ 0x00A5F417);   # id próprio (o jogo só compara ids iguais)
my $body = join '', map { pack('f4 f4 V4', @$_) } @o;
my $file = $hdr . $body . substr($hdr, 0, 16);

# ---------------------------------------------------------------------------------------------------------------
# .nav: a rede da IA (bloco WVAN) fica igual; o bloco RVAN no fim (largada, grid de 16, chegada e os 96 checkpoints)
# é refeito. Na Golias a largada/chegada fica na areia (ponto 1291) e 10 checkpoints estão no trecho trocado.
# Formato (conferido na Route2500.nav): cabeçalho 0x60 {'RVAN', 0x102, id, tamanho-0x20, centro do último checkpoint
# x2, ..., +0x48 nº de checkpoints, +0x4C nº de marcas (18), +0x50 tamanho das strings}; checkpoints de 0x60 bytes
# (6 vec4: centro, +10 m, -10 m, +7,8 m, -7,8 m, centro; "+" = lado do vetor lateral da .owt); marcas de 48 bytes
# {pos, rumo, offset do nome, 0, '????????'} (finish_line, start_location_000..015, start_line); strings; 16 bytes finais
# = cópia dos 16 primeiros.
# ---------------------------------------------------------------------------------------------------------------
my $nav = do { open my $nh, '<:raw', "$dir/Route2500.nav" or die "Route2500.nav: $!"; local $/; my $x = <$nh>; close $nh; $x };
die "Route2500.nav: não é WVAN\n" unless substr($nav, 0, 4) eq 'WVAN';
my $ri = index($nav, 'RVAN');
die "Route2500.nav: sem bloco RVAN no lugar esperado\n" unless $ri > 0 && unpack('V', substr($nav, 12, 4)) == $ri - 0x20;
my $rb = substr($nav, $ri);
die "RVAN: versão/tamanho inesperados\n" unless unpack('V', substr($rb, 4, 4)) == 0x102 && unpack('V', substr($rb, 12, 4)) == length($rb) - 0x20
    && substr($rb, -16) eq substr($rb, 0, 16);
my ($ngate, $nmark, $nstr) = unpack('V3', substr($rb, 0x48, 12));
die "RVAN: esperava 96 checkpoints e 18 marcas\n" unless $ngate == 96 && $nmark == 18;
my $mk0 = 0x60 + $ngate * 0x60; my $st0 = $mk0 + $nmark * 48;
my @mk = map { my $q = substr($rb, $mk0 + $_ * 48, 48); { pos => [unpack('f3', $q)], dir => [unpack('f3', substr($q, 16, 12))],
    so => unpack('V', substr($q, 32, 4)), raw => $q } } 0 .. $nmark - 1;
my $mname = sub { my ($so) = @_; (substr($rb, $st0 + $so) =~ /^([^\0]*)/)[0] };
die "RVAN: marcas fora da ordem esperada\n" unless $mname->($mk[0]{so}) eq 'finish_line' && $mname->($mk[17]{so}) eq 'start_line'
    && $mname->($mk[1]{so}) eq 'start_location_000';

# comprimentos acumulados (horizontais) e ponto a uma distância s ao longo de uma rota fechada
sub arcs { my ($p) = @_; my @L = (0); push @L, $L[-1] + dist($p->[$_ - 1], $p->[$_]) for 1 .. $#$p; return (\@L, $L[-1] + dist($p->[-1], $p->[0])); }
my ($Lg, $Tg) = arcs($g); my ($Lo, $To) = arcs(\@o);
die "a rota não fecha (Golias não é circuito?)\n" unless dist($g->[-1], $g->[0]) < 4;
sub nearest { my ($p, $x, $z, $lo, $hi) = @_; my ($bi, $bd) = (-1, 1e30);
    for my $i ($lo .. $hi) { my $q = ($p->[$i][0] - $x)**2 + ($p->[$i][2] - $z)**2; ($bi, $bd) = ($i, $q) if $q < $bd; } return ($bi, sqrt $bd); }
sub at { my ($p, $L, $T, $s) = @_; $s -= $T * int($s / $T); $s += $T if $s < 0;
    my ($lo, $hi) = (0, $#$p); while ($hi - $lo > 1) { my $m = ($lo + $hi) >> 1; if ($L->[$m] <= $s) { $lo = $m } else { $hi = $m } }
    my $i = $L->[$hi] <= $s ? $hi : $lo; my $j = ($i + 1) % @$p; my $seg = ($j ? $L->[$j] : $T) - $L->[$i]; my $u = $seg > 0 ? ($s - $L->[$i]) / $seg : 0;
    my ($a, $b) = ($p->[$i], $p->[$j]); my @c = map { $a->[$_] + ($b->[$_] - $a->[$_]) * $u } 0 .. 2;
    my @t = ($b->[0] - $a->[0], $b->[2] - $a->[2]); my $tl = sqrt($t[0]**2 + $t[1]**2) || 1; @t = map { $_ / $tl } @t;
    my @v = ($a->[4], $a->[6]); my $vl = sqrt($v[0]**2 + $v[1]**2) || 1; @v = map { $_ / $vl } @v;
    return (\@c, \@t, \@v, $i); }
# projeção de um ponto na Golias: distância ao longo dela, deslocamento lateral (lado do vetor) e altura acima da linha
sub on_golias { my ($P) = @_; my ($i) = nearest($g, $P->[0], $P->[2], 0, $#$g); my $j = ($i + 1) % @$g;
    my @t = ($g->[$j][0] - $g->[$i][0], $g->[$j][2] - $g->[$i][2]); my $tl = sqrt($t[0]**2 + $t[1]**2); @t = map { $_ / $tl } @t;
    my ($dx, $dz) = ($P->[0] - $g->[$i][0], $P->[2] - $g->[$i][2]); my $al = $dx * $t[0] + $dz * $t[1];
    my @v = ($g->[$i][4], $g->[$i][6]); my $vl = sqrt($v[0]**2 + $v[1]**2); @v = map { $_ / $vl } @v;
    return ($Lg->[$i] + $al, $dx * $v[0] + $dz * $v[1], $P->[1] - $g->[$i][1], $i); }

# largada nova (1.13.0): no pórtico FINISH_LINE_4005 do jogo (GameObjs.xml da ribbon_00), que fica no asfalto da rota nova,
# ~400 m da largada da Golias. O mod faz o jogo usar esse pórtico na Golias (Asfalto) (não há pórtico para a rota 2501).
# O trecho trocado vai de $S até $Nn na rota nova.
my $Nn = @o - (@$g - $N);
my ($s0g, undef, $sdy, $gstart) = on_golias($mk[17]{pos});
die "largada da Golias fora do trecho trocado (ponto $gstart)\n" unless $gstart > $S && $gstart < $N;
my ($So, $gdist) = nearest(\@o, 4282.852, -4696.679, $S, $Nn - 1);
die "pórtico 4005 longe da rota nova\n" if $gdist > 3;
my $sd = dist($o[$So], $mk[17]{pos});
die "largada nova perto demais da original\n" if $sd < 300;
my $s0 = $Lo->[$So];
die "largada nova perto demais das emendas\n" unless $s0 - $Lo->[$S] > 250 && $Lo->[$Nn] - $s0 > 100;

sub vec4 { pack('f4', @_[0 .. 2], 0) }
sub mark { my ($s, $lat, $dy, $diry, $so) = @_; my ($c, $t, $v) = at(\@o, $Lo, $To, $s);
    my $h = sqrt(1 - $diry**2);
    return vec4($c->[0] + $lat * $v->[0], $c->[1] + $dy, $c->[2] + $lat * $v->[1]) . vec4($t->[0] * $h, $diry, $t->[1] * $h)
         . pack('V2', $so, 0) . '????????'; }
my @newmk;
for my $k (0 .. $nmark - 1) {
    my $m = $mk[$k];
    if ($k == 0 || $k == 17) { push @newmk, mark($s0, 0, $sdy, $m->{dir}[1], $m->{so}); next; }   # chegada e largada
    my ($sg, $lat, $dy) = on_golias($m->{pos});
    my $behind = $s0g - $sg; die "grid fora do esperado\n" unless $behind > 0 && $behind < 400;
    push @newmk, mark($s0 - $behind, $lat, $dy, $m->{dir}[1], $m->{so});
}

# checkpoints: os que não estão no trecho trocado ficam iguais (só mudam de ordem); no asfalto entram novos, a ~480 m
my @gates;   # [distância depois da largada, bytes]
my $Lgate = sub { my ($s) = @_; my ($c, $t, $v) = at(\@o, $Lo, $To, $s);
    return join '', map { my ($w) = $_; vec4($c->[0] + $w * $v->[0], $c->[1], $c->[2] + $w * $v->[1]) } (0, 10, -10, 7.8, -7.8, 0); };
my $kept = 0;
for my $k (0 .. $ngate - 1) {
    my $raw = substr($rb, 0x60 + $k * 0x60, 0x60);
    my ($sg, undef, undef, $gi) = on_golias([unpack('f3', $raw)]);
    next if $gi >= $S && $gi < $N;   # no trecho trocado (inclui o da chegada)
    my $ni = $gi < $S ? $gi : $gi - $N + $Nn;
    my $d = $Lo->[$ni] - $s0; $d += $To if $d <= 0;
    push @gates, [$d, $raw]; ++$kept;
}
my $len_asf = $Lo->[$Nn] - $Lo->[$S]; my $k_asf = int($len_asf / 480 + 0.5);
for my $j (1 .. $k_asf - 1) {
    my $s = $Lo->[$S] + $j * $len_asf / $k_asf; my $d = $s - $s0; $d += $To if $d <= 0;
    next if $d < 150 || $To - $d < 150;   # longe da largada/chegada
    push @gates, [$d, $Lgate->($s)];
}
push @gates, [$To, $Lgate->($s0)];   # o último é a chegada, na linha de largada
# 1.13.2: 1º checkpoint depois da largada, logo depois da junção do T (o antigo, da Golias, ficava na boca da junção, onde o
# asfalto alarga, e parecia torto para a esquerda). Centro = centro da pista (pontos da Route4005) e as pontas nas bordas
# do asfalto (largura da própria .owt; os checkpoints do jogo aceitam largura própria, ver Route1371.nav).
{   my ($gi, $gdd) = nearest(\@o, 4050, -5024, $E + 1, $T5);
    die "1º checkpoint: ponto longe da pista\n" if $gdd > 3;
    my $s = $Lo->[$gi]; my ($c, $t, $v, $ii) = at(\@o, $Lo, $To, $s); my $w = hw($o[$ii]);
    my $d = $s - $s0; $d += $To if $d <= 0;
    push @gates, [$d, join '', map { my ($k) = $_; vec4($c->[0] + $k * $v->[0], $c->[1], $c->[2] + $k * $v->[1]) } (0, 10, -10, 7.8, -7.8, 0)];
    printf STDERR "1º checkpoint: (%.1f, %.1f), %.0f m depois da largada, postes a 7,8 m do centro (largura padrão do jogo; 1.13.2 usava a meia-largura da .owt, 4,7 m nos postes: estreito)\n", $c->[0], $c->[2], $d;
}
@gates = sort { $a->[0] <=> $b->[0] } @gates;
for my $i (1 .. $#gates) { die "checkpoints a menos de 60 m\n" if $gates[$i][0] - $gates[$i - 1][0] < 60; }
my $ng = @gates;
my $strs = substr($rb, $st0, length($rb) - 16 - $st0);
my $rh = substr($rb, 0, 0x60);
my $rlen = 0x60 + $ng * 0x60 + $nmark * 48 + length($strs) + 16;
substr($rh, 0x0C, 4) = pack('V', $rlen - 0x20);
substr($rh, 0x10, 16) = substr($gates[-1][1], 0, 16);
substr($rh, 0x20, 16) = substr($gates[-1][1], 0, 16);
substr($rh, 0x48, 4) = pack('V', $ng);
my $rnew = $rh . join('', map { $_->[1] } @gates) . join('', @newmk) . $strs;
$rnew .= substr($rnew, 0, 16);
die "RVAN: tamanho errado\n" unless length($rnew) == $rlen;
$nav = substr($nav, 0, $ri) . $rnew;

# 1.13.0: a rede WVAN (o caminho que o minimapa desenha) é uma corrente de ~2259 nós a ~20 m, registros de 40 bytes a
# partir de 0x80 {u32 índice, 0, -1, -1, u32 id, f32 x, y, z, 1, 0}. A estrutura (ligações) fica igual; só os nós do
# trecho trocado (na areia) mudam de lugar: vão para o asfalto, na mesma proporção do trecho.
my $nn = unpack('V', substr($nav, 0x58, 4)) ;
die "WVAN: nº de nós inesperado\n" unless $nn == 2259 && substr($nav, 0x80 + $nn * 40, 8) eq '????????';
my ($moved, $Lsg, $Leg) = (0, $Lg->[$S], $Lg->[$N]);
for my $k (0 .. $nn - 1) {
    my $o = 0x80 + $k * 40; my @r = unpack('V5 f3 V2', substr($nav, $o, 40));
    die "WVAN: nó $k fora do formato\n" unless $r[2] == 0xFFFFFFFF && $r[3] == 0xFFFFFFFF && $r[8] >= 1 && $r[8] <= 4;
    my ($sg, $lat, $dy, $gi) = on_golias([@r[5 .. 7]]);
    next unless $gi >= $S && $gi < $N && abs($lat) < 30;
    my $sn = $Lo->[$S] + ($sg - $Lsg) * ($Lo->[$Nn] - $Lo->[$S]) / ($Leg - $Lsg);
    my ($c, undef, $v) = at(\@o, $Lo, $To, $sn);
    substr($nav, $o + 20, 12) = pack('f3', $c->[0] + $lat * $v->[0], $c->[1] + $dy, $c->[2] + $lat * $v->[1]);
    ++$moved;
}
die "WVAN: poucos nós no trecho trocado ($moved)\n" if $moved < 100;
printf STDERR "nav: %d nós da rede (minimapa) levados da areia para o asfalto\n", $moved;

# 1.13.0: a linha (.owt) começa na largada (o ponto 0 da Golias fica fora do asfalto; o ícone parecia seguir ele)
my @rot = (@o[$So .. $#o], @o[0 .. $So - 1]);
for my $i (1 .. $#rot) { my $dd = dist($rot[$i - 1], $rot[$i]); die sprintf("rotação: salto de %.1f m no ponto %d\n", $dd, $i) if $dd > 4.0 || $dd < 0.3; }
$body = join '', map { pack('f4 f4 V4', @$_) } @rot;
$file = $hdr . $body . substr($hdr, 0, 16);
my ($sc) = at(\@o, $Lo, $To, $s0);
printf STDERR "nav: largada no asfalto (%.0f, %.0f), a %.0f m da largada da Golias na areia; %d checkpoints (%d mantidos, %d novos no asfalto)\n",
    $sc->[0], $sc->[2], $sd, $ng, $kept, $ng - $kept;
if ($csv) { open my $c, '>', "$csv.nav.csv" or die; for my $q (@gates) { my @p = unpack('f3', $q->[1]); printf $c "1,%.1f,%.1f,%.1f\n", @p; }
    for my $q (@newmk) { my @p = unpack('f3', $q); printf $c "0,%.1f,%.1f,%.1f\n", @p; } close $c; }

if ($out =~ /\.h$/i) {
    open my $fh, q{>}, $out or die "$out: $!";
    print $fh "// Gerado por tools/golias_asfalto.pl a partir da copia do jogo do usuario. Nao distribuir.\n#pragma once\n";
    for ([kGoliasAsfaltoOwt => $file], [kGoliasAsfaltoNav => $nav]) {
        my ($name, $d) = @$_;
        print $fh "alignas(16) const unsigned char ${name}[] = {\n";
        for (my $i = 0; $i < length $d; $i += 32) { print $fh join(q{,}, map { sprintf q{0x%02X}, $_ } unpack q{C*}, substr($d, $i, 32)), ",\n"; }
        print $fh "};\n";
    }
    close $fh;
} else { open my $fh, q{>:raw}, $out or die "$out: $!"; print $fh $file; close $fh;
    (my $no = $out) =~ s{\.owt$}{.nav}i; die "saida deve terminar em .owt\n" if $no eq $out; open $fh, q{>:raw}, $no or die; print $fh $nav; close $fh; }
if ($csv) { open my $c, '>', $csv or die; my $L = 0; for my $i (0 .. $#o) { $L += dist($o[$i-1], $o[$i]) if $i;
    printf $c "%d,%.1f,%.2f,%.1f,%.0f\n", $i, $o[$i][0], $o[$i][1], $o[$i][2], $L; } close $c; }
my $L = 0; $L += dist($o[$_ - 1], $o[$_]) for 1 .. $#o;
printf STDERR "ok: %d pontos (Golias %d), %.1f km (curva do T pela Route4005: %d pontos, %.0f m); %d bytes\n", $n, scalar @$g, $L / 1000, $steps - 1, $len, length $file;
