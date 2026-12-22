# 1.26.0: SUBSTITUÍDO por src/gerador (C++): o Dev Menu monta isto ao rodar, a partir do jogo de quem instalou. Fica como referência.
use strict;
use warnings;
use Digest::SHA qw(sha256_hex);
use Fcntl qw(O_WRONLY O_CREAT O_EXCL);
use List::Util qw(min max);

# Protótipo local para SVPF v65 da Austrália. Produz dois arquivos auxiliares
# em pasta nova. Os dados de geometria continuam nos GeoChunks do jogo.
my ($dir,$out)=@ARGV;
die "Uso: grid_asfalto.pl ribbon_00 pasta_nova\n" unless defined $out;
sub original {
    my ($name,$hash)=@_;
    open my $f,'<:raw',"$dir/$name" or die "$name: $!";
    local $/; my $data=<$f>;
    die "Versão diferente: $name" unless sha256_hex($data) eq lc $hash;
    return $data;
}
my $pvs=original('Australia_00.pvs','4317A8DC537C939D18C05FF4B22C4D684B2F931CE7221592BF390D33B7392887');
my $xml=original('GameObjs.xml','9890C8624B16C5C59F1D212E1EB6B4F3274713BA957A73FFFC6FF4C8BFC05091');
my ($src)=$xml=~m{(    <Obj GameplayID="FINISH_LINE_2500">.*?</Obj>)}s;
my ($dst)=$xml=~m{(    <Obj GameplayID="FINISH_LINE_4005">.*?</Obj>)}s;
die "Localizadores" unless $src=~/LocatorTableIndex value="3"/ && $dst=~/LocatorTableIndex value="4"/;
my @from=map {split /,/} $src=~/<Pos value="([^"]+)"/;
my @to=map {split /,/} $dst=~/<Pos value="([^"]+)"/;
sub angle {
    my ($x,$y,$z)=split /,/,shift;
    die "Eixo" if $y || abs($x*$x+$z*$z-1)>0.00001;
    return atan2($x,$z);
}
my $yaw=angle($dst=~/<ZAxis value="([^"]+)"/)-angle($src=~/<ZAxis value="([^"]+)"/);
my ($c,$s)=(cos($yaw),sin($yaw));
my $new=$dst;
$new=~s/FINISH_LINE_4005/FINISH_LINE_2501/;
$new=~s/LocatorTableIndex value="4"/LocatorTableIndex value="3"/;
my $nl=$xml=~/\r\n/ ? "\r\n":"\n";
$xml=~s{  </Objs>}{$new$nl  </Objs>} or die "Objs";

# Matrizes com translação na última linha. A rotação segue o ZAxis dos
# dois localizadores. Estimar o caimento longitudinal pelas duas linhas centrais.
sub slope {
    my ($route,$point)=@_;
    open my $f,'<:raw',"$dir/../../../openworld/australia/aitracks/Route$route.owt" or die "$!";
    local $/;my $data=<$f>;
    die "OWT" unless substr($data,0,4) eq 'FTWO';
    my $count=unpack('V',substr($data,80,4));
    my (@h,$best,$idx);
    for my $i (0..$count-1){
        my ($x,$y,$z)=unpack('f<3',substr($data,96+48*$i,12));
        my $dist=($x-$point->[0])**2+($z-$point->[2])**2;
        if (!defined($best)||$dist<$best){$best=$dist;$idx=$i}
        push @h,[$x,$y,$z];
    }
    die "Rota distante" if $best>9 || $idx<15 || $idx+15>=$count;
    my @d=map {$h[$idx-15][$_]-$h[$idx+15][$_]} 0..2;
    die "Sentido" if $d[2]<0;
    return atan2($d[1],sqrt($d[0]**2+$d[2]**2));
}
my $pitch=slope(4005,\@to)-slope(2500,\@from);
die "Inclinação" if abs($pitch)>0.1;
my $target=angle($dst=~/<ZAxis value="([^"]+)"/);
sub rotate {
    my ($x,$y,$z,$p)=@_;
    my ($u,$v)=($c*$x+$s*$z,-$s*$x+$c*$z);
    my ($sx,$sz)=(sin($target),cos($target));
    my $long=$sx*$u+$sz*$v;
    my $diff=$long*(cos($p)-1)-$y*sin($p);
    return ($u+$diff*$sx,$y*cos($p)+$long*sin($p),$v+$diff*$sz);
}
my %wanted=map {$_=>1} (32901,33592,35893,36257,11896,11271);
my $pos=40;
my $extra='';
my $count=unpack('V',substr($pvs,36,4));
die "Contagem" unless $count==53783;
for (1..$count){
    my $start=$pos;
    my (@v)=unpack('f<24V2C',substr($pvs,$pos,105));
    $pos+=105;
    next unless $v[26];
    my $n=ord substr($pvs,$pos++,1);
    my @ids=unpack("v$n",substr($pvs,$pos,$n*2));
    $pos+=2*$n+4;
    my $end=index($pvs,"\0",$pos);
    die "Nome" if $end<$pos;
    my $name=substr($pvs,$pos,$end-$pos);
    $pos=$end+1;
    die "2501 já existe" if grep {$_==2501} @ids;
    next unless delete $wanted{$v[24]};
    my $gate=$v[24]==11271;
    die "Grupo" unless "@ids" eq ($gate?'2500':'1371 2383 2500') && $name eq ($gate?'FINISH_LINE_2500':'');
    die "Matriz" unless "@v[0..15]" eq '1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1';
    my $p=$gate ? 0 : $pitch;
    my @mat;
    for my $i (0..2) {push @mat,rotate(($i==0?1:0),($i==1?1:0),($i==2?1:0),$p),0}
    my @r=rotate(@from,$p);
    push @mat,(map {$to[$_]-$r[$_]} 0..2),1;
    @mat=unpack('f<16',pack('f<16',@mat));
    my $apply=sub {
        my ($x,$y,$z)=@_;
        return map {$x*$mat[$_]+$y*$mat[$_+4]+$z*$mat[$_+8]+$mat[$_+12]} 0..2;
    };
    my @check=$apply->(@from);
    die "Erro na origem" if grep {abs($check[$_]-$to[$_])>0.001} 0..2;
    my @corners;
    for my $i (0..7) {
        push @corners,[$apply->(map {$v[16+$_+4*(($i>>$_)&1)]} 0..2)];
    }
    my @box=@v[16..23];
    for my $j (0..2){
        $box[$j]=min(map {$_->[$j]} @corners);
        $box[$j+4]=max(map {$_->[$j]} @corners);
    }
    printf "%d [%.2f %.2f %.2f] [%.2f %.2f %.2f]\n",$v[24],@box[0..2,4..6];
    # Preservar identificadores da geometria, flag e os quatro bytes após a lista.
    $extra.=pack('f<24',@mat,@box).substr($pvs,$start+96,9).pack('Cv',1,2501).
        substr($pvs,$end-length($name)-4,4).($gate?'FINISH_LINE_2501':'')."\0";
}
die "Bloco" if keys(%wanted) || $pos!=0x578485 || length($extra)!=694;
substr($pvs,$pos,0)=$extra;
substr($pvs,36,4)=pack('V',$count+6);
mkdir $out or die "$out: $!";
for my $pair (['Australia_00.pvs',\$pvs],['GameObjs.xml',\$xml]){
    my ($name,$ref)=@$pair;
    sysopen my $f,"$out/$name",O_WRONLY|O_CREAT|O_EXCL or die "$!";
    binmode $f;print $f $$ref or die "$!";close $f or die "$!";
    printf "%s %d %s\n",$name,length($$ref),sha256_hex($$ref);
}
