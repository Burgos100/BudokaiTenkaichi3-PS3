#!/usr/bin/env bash
# Usage: run.sh <bt3-usa directory> <game directory> [USA ISO]
# Run after ps3make.sh. The test uses Perl and OpenSSL to check the output independently.
set -euo pipefail
if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "Usage: $0 <bt3-usa directory> <game directory> [USA ISO]" >&2
    exit 2
fi
disc="$(cd "$1" && pwd)"
game="$(cd "$2" && pwd)"
iso=
if [ "$#" = 3 ]; then
    iso="$(cd "$(dirname "$3")" && pwd)/$(basename "$3")"
fi
cd "$(dirname "$0")/../../.."
root="$PWD"
out="$root/port/build/ps3make"
exe=bt3-make-pkg
case "$(uname -s)" in MINGW*|MSYS*|UCRT*) exe+=.exe ;; esac
work="$(mktemp -d "$out/test.XXXXXXXX")"
trap 'if [ "$?" = 0 ]; then rm -rf -- "$work"; else echo "Test files: $work" >&2; fi' EXIT
mkdir "$work/Prueba con tildes á"
cd "$work/Prueba con tildes á"
mkdir game game/USRDIR
cp "$out/$exe" .
cp "$game/"{PARAM.SFO,ICON0.PNG} game/
cp "$game/USRDIR/"{EBOOT.BIN,EBOOT.BIN.dat,ICON0.PNG,bt3_settings.txt} game/USRDIR/

make_iso() {
    perl - "$@" <<'PERL'
use strict;
use warnings;
use File::Find;
use File::Copy qw(copy);
use IO::Handle;

my ($out, $root, $minimal) = @ARGV;
my $sector = 2048;
my @dirs = ('');
my %files;
if (defined $root) {
    chdir $root or die "$root: $!";
    find({ no_chdir => 1, wanted => sub {
        my $name = $File::Find::name;
        $name =~ s!^\./!!;
        return unless $name =~ m!^(?:SL[UE]S_\d+\.\d+$|(?:BIN|DATA)(?:/|$))!;
        return if $minimal && $name =~ m!^DATA(?:/|$)!;
        if (-d) {
            push @dirs, $name;
        } elsif (-f) {
            $files{$name} = -s;
        }
    }}, '.');
}
@dirs = sort @dirs;
my (%dir_num, %lba);
$dir_num{$dirs[$_]} = $_ + 1 for 0 .. $#dirs;
$lba{$dirs[$_]} = $_ + 20 for 0 .. $#dirs;
my $end = 20 + @dirs;
for my $name (sort keys %files) {
    $lba{$name} = $end;
    $end += int(($files{$name} + $sector - 1) / $sector);
}

sub both16 { pack('vn', $_[0], $_[0]) }
sub both32 { pack('VN', $_[0], $_[0]) }
sub record {
    my ($name, $lba, $len, $folder) = @_;
    my $size = 33 + length($name) + (length($name) % 2 == 0);
    return pack('CC', $size, 0) . both32($lba) . both32($len) .
           pack('C7CCC', 106,1,1,0,0,0,0, $folder ? 2 : 0, 0,0) .
           both16(1) . pack('C', length $name) . $name . chr(0) x ($size - 33 - length($name));
}
sub block {
    die 'fixture directory exceeds one sector' if length($_[0]) > $sector;
    return $_[0] . chr(0) x ($sector - length($_[0]));
}
sub parent {
    my ($dir) = @_;
    return $dir =~ m!^(.*)/! ? $1 : '';
}
sub leaf {
    my ($name) = @_;
    $name =~ s!.*/!!;
    return $name;
}
my ($little, $big) = ('', '');
for my $dir (@dirs) {
    my $name = $dir eq '' ? chr(0) : leaf($dir);
    my $tail = $name . chr(0) x (length($name) % 2);
    $little .= pack('CCVv', length($name), 0, $lba{$dir}, $dir_num{parent($dir)}) . $tail;
    $big    .= pack('CCNn', length($name), 0, $lba{$dir}, $dir_num{parent($dir)}) . $tail;
}
my $desc = "\x01CD001\x01\0" . pack('A32A32', 'PLAYSTATION', 'BT3 TEST') . chr(0) x 8 .
           both32($end) . chr(0) x 32 . both16(1) . both16(1) . both16($sector) .
           both32(length $little) . pack('VVNN', 18, 0, 19, 0) . record(chr(0), 20, $sector, 1);
open my $iso, '>:raw', $out or die "$out: $!";
$iso->autoflush(1);
print $iso chr(0) x (16 * $sector), block($desc), block("\xffCD001\x01"), block($little), block($big);
for my $dir (@dirs) {
    my $records = record(chr(0), $lba{$dir}, $sector, 1) .
                  record(chr(1), $lba{parent($dir)}, $sector, 1);
    for my $child (@dirs) {
        next unless $child ne '' && parent($child) eq $dir;
        $records .= record(leaf($child), $lba{$child}, $sector, 1);
    }
    for my $file (sort keys %files) {
        next unless parent($file) eq $dir;
        $records .= record(leaf($file) . ';1', $lba{$file}, $files{$file}, 0);
    }
    print $iso block($records);
}
for my $file (sort keys %files) {
    copy($file, $iso) or die "$file: $!";
    print $iso chr(0) x (($sector - $files{$file} % $sector) % $sector);
}
close $iso or die "$out: $!";
PERL
}

if [ -z "$iso" ]; then
    iso="$PWD/Disco de prueba USA á.iso"
    echo "Building USA test ISO"
    make_iso "$iso" "$disc"
fi
make_iso "$PWD/wrong.iso"
head -c 65536 "$iso" > short.iso

reject() {
    local input=$1 output=$2 message=$3
    if "./$exe" "$input" "$output" > rejected.log 2>&1; then
        echo "Unexpected success: $input -> $output" >&2
        return 1
    fi
    cat rejected.log
    grep -F "$message" rejected.log > /dev/null
    test ! -e "$output" && test ! -e "$output.part"
    test -z "$(find . -maxdepth 1 -name '.bt3-pkg-*' -print -quit)"
}

# Discs that cannot serve: each is told apart.
mkdir europea cambiada cambiada/BIN sin-datos sin-datos/BIN
echo PAL > europea/SLES_549.45
cp "$disc/SLUS_216.78" cambiada/
head -c 563000 "$disc/BIN/DBZP.BIN" > cambiada/BIN/DBZP.BIN
cp "$disc/SLUS_216.78" sin-datos/
cp "$disc/BIN/DBZP.BIN" sin-datos/BIN/
for name in cambiada sin-datos; do make_iso "$PWD/$name.iso" "$PWD/$name"; done
make_iso "$PWD/europea.iso" "$PWD/europea"
{ head -c 24 /dev/zero; printf '\x5D\x1C\x9E\xA3'; head -c 65536 /dev/zero; } > wii.iso
{ printf CISO; head -c 65536 /dev/zero; } > comprimida.iso
reject wrong.iso rejected.pkg 'not a Budokai Tenkaichi 3 one'
reject europea.iso rejected.pkg 'a European one (SLES_549.45)'
reject cambiada.iso rejected.pkg 'too different for the game to use'
reject sin-datos.iso rejected.pkg 'it has no DATA/PZS3US0.AFS'
reject wii.iso rejected.pkg 'a Wii one'
reject comprimida.iso rejected.pkg 'is compressed'
# A program with a text of its data changed, and archives without the menu's sheets: a package all the same.
mkdir sin-datos/DATA
perl -pi -e 'BEGIN { binmode STDIN; binmode STDOUT } s/pzs3us2\.afs/PZS3US2.afs/' sin-datos/SLUS_216.78
for n in 0 1 2; do printf 'AFS\0\0\0\0\0' > "sin-datos/DATA/PZS3US$n.AFS"; done
make_iso "$PWD/modificada.iso" "$PWD/sin-datos"
"./$exe" modificada.iso modificada.pkg 2>&1 | tee modificada.log
grep -F 'Modified ISO' modificada.log > /dev/null
test -s modificada.pkg
reject short.iso rejected.pkg 'cut short'
touch blocked-parent
reject "$iso" blocked-parent/rejected.pkg 'Cannot write PKG'
if [ -d /dev/shm ] && [ "$(df -Pk /dev/shm | awk 'NR == 2 {print $4}')" -lt 3027344 ]; then
    reject "$iso" "/dev/shm/bt3-test-$$.pkg" 'Not enough disk space'
else
    echo 'SKIP: /dev/shm is missing or has at least 3.1 GB free'
fi

pkg="Paquete de prueba á.pkg"
"./$exe" "$iso" "$pkg" 2>&1 | tee paquete.log
menu=1
! grep -F 'Translated ISO' paquete.log > /dev/null || menu=0 # (a translated disc's package goes without the menu's letters)
# Start the CTR stream at the beginning of the file, 20 blocks before the encrypted payload.
read -r count iv < <(perl -MMath::BigInt -e '
    open my $in, "<:raw", $ARGV[0] or die $!;
    seek $in, 20, 0; read $in, my $n, 4;
    seek $in, 112, 0; read $in, my $key, 16;
    my $counter = Math::BigInt->from_hex(unpack "H*", $key);
    $counter->bsub(20)->bmod(Math::BigInt->new(2)->bpow(128));
    my $hex = substr($counter->as_hex, 2);
    print unpack("N", $n), " ", "0" x (32 - length($hex)), $hex, "\n";
' "$pkg")
cat > "$work/compare.pl" <<'PERL'
use strict;
use warnings;
use File::Find;
binmode STDIN;
my ($count, $disc, $assets, $menu) = @ARGV;
my %expected = map { $_ => "game/$_" } qw(PARAM.SFO ICON0.PNG USRDIR/EBOOT.BIN USRDIR/EBOOT.BIN.dat USRDIR/ICON0.PNG USRDIR/bt3_settings.txt);
my $prefix = 'USRDIR/bt3-usa/';
for my $p (qw(SLUS_216.78 BIN/DBZP.BIN)) {
    $expected{$prefix . $p} = "$disc/$p";
}
find({ no_chdir => 1, wanted => sub {
    my $file = $File::Find::name;
    $expected{$prefix . substr($file, length($disc) + 1)} = $file if -f $file;
}}, "$disc/DATA");
for my $name ($menu ? qw(bt3_menu_font.bin bt3_menu_labels.bin) : ()) {
    $expected{$prefix . "game-text/assets/$name"} = "$assets/$name";
}
sub exact {
    my ($fh, $n) = @_;
    my $result = '';
    while (length($result) < $n) {
        read $fh, my $chunk, $n - length($result) or die "short read\n";
        $result .= $chunk;
    }
    return $result;
}
exact(\*STDIN, 320);
my $at = $count * 32;
my $table = exact(\*STDIN, $at);
my @entries;
my %dir;
my $checked = 0;
for my $i (0 .. $count - 1) {
    push @entries, [unpack 'NNQ>Q>NN', substr($table, $i * 32, 32)];
}
my $names = exact(\*STDIN, $entries[0][2] - $at);
for my $entry (@entries) {
    my ($start, $len, $offset, $size, $type) = @$entry;
    my $name = substr($names, $start - $count * 32, $len);
    $at += length($names) if $at == $count * 32;
    die "$name: unexpected offset\n" if $offset != $at;
    die "$name: missing parent directory\n" if $name =~ m!^(.*)/! && !$dir{$1};
    if ($type == 0x80000004) {
        die "$name: invalid folder\n" if $size || $dir{$name}++;
        next;
    }
    if ($name eq 'USRDIR/fingerprint.bin') { # what src/plat_fprint.c keeps: every file of its list, with what was hashed
        my $cache = exact(\*STDIN, $size);
        exact(\*STDIN, (16 - $size % 16) % 16);
        my ($magic, $version, $files) = unpack 'a4VV', $cache;
        my $pos = 12;
        for (1 .. $files) {
            my ($time, $items) = unpack 'x12Q<x4V', substr($cache, $pos, 28);
            die "$name: a file without items\n" if $time != 1 || $items == 0 || $items == 0xFFFFFFFF;
            $pos += 28 + 12 * $items;
        }
        die "$name: not whole\n" if $magic ne 'BT3F' || $files != 1780 || $pos != $size;
        $checked = 1;
        $at += $size + (16 - $size % 16) % 16;
        next;
    }
    my $path = delete $expected{$name} or die "$name: unexpected file\n";
    open my $file, '<:raw', $path or die "$path: $!";
    my $left = -s $file;
    my $padding = $size - $left;
    die "$name: wrong size\n" if $padding < 0 || $padding > ($name eq 'USRDIR/EBOOT.BIN' ? 63 : 0);
    while ($left) {
        my $n = $left < 1048576 ? $left : 1048576;
        die "$name: bytes differ\n" if exact(\*STDIN, $n) ne exact($file, $n);
        $left -= $n;
    }
    $padding += (16 - $size % 16) % 16;
    die "$name: wrong padding\n" if exact(\*STDIN, $padding) ne chr(0) x $padding;
    $at += $size + (16 - $size % 16) % 16;
}
die "no data check in the package\n" if !$checked;
die "missing files: " . join(', ', sort keys %expected) . "\n" if %expected;
1 while read STDIN, my $tail, 1048576;
print "PKG disc files, supplied files and ", $menu ? "both menu assets" : "no menu asset", " match byte for byte\n";
PERL
openssl enc -d -aes-128-ctr -K 2e7b71d7c9c9a14ea3221f188828b8f8 -iv "$iv" \
    -bufsize 1048576 -in "$pkg" |
    perl "$work/compare.pl" "$count" "$disc" "$root/port/ps3/assets" "$menu"

if [ "$(uname -s)" = Linux ]; then
    mkdir listo cancelar error
    echo "Existing file" > listo/BT3P00001.pkg
    window() {
        SDL_RENDER_DRIVER=software BT3_PKG_ISO="$1" BT3_PKG_OUT="$PWD/$2" \
            BT3_PKG_SHOT="$PWD/$2" BT3_PKG_LANG="$3" BT3_PKG_QUIT=1 BT3_PKG_CANCEL="${4:-0}" \
            xvfb-run -a "./$exe"
    }
    bmp() {
        test "$(head -c 2 "$1.bmp")" = BM
    }
    window "$iso" listo es
    cmp "$pkg" "listo/BT3P00001 (2).pkg"
    test "$(cat listo/BT3P00001.pkg)" = "Existing file"
    bmp listo_elegir
    bmp listo_creando
    bmp listo_50
    bmp listo_listo
    test "$(find listo -mindepth 1 -maxdepth 1 | wc -l)" -eq 2

    make_iso "$PWD/sin-menu.iso" "$disc" minimal
    for scenario in cancelar error; do
        input="$iso"
        cancel=1
        if [ "$scenario" = error ]; then
            input="$PWD/sin-menu.iso"
            cancel=0
        fi
        status=0
        window "$input" "$scenario" en "$cancel" || status=$?
        test "$status" -eq 1
        [ "$scenario" = error ] || bmp cancelar_creando # (a disc without archives is told before it starts)
        bmp "${scenario}_error"
        test -z "$(find "$scenario" -mindepth 1 -print -quit)"
    done
    bmp cancelar_50
    echo "Window PKG matches the validated CLI package; cancellation and failure leave no files"
fi
