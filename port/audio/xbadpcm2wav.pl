#!/usr/bin/perl
# Converts Xbox ADPCM audio from the retail data to .wav, using the same block
# layout as the engine's decoder (_DecodeWave in Lib/Fang2/dx/fdx8audio.cpp),
# so decoding can be checked by ear without running the game.
#
#   xbadpcm2wav.pl stream <file.wvs> <out.wav>
#   xbadpcm2wav.pl bank <mettlearms_xb.mst> <bank.wvb> <outdir>   (one .wav per wave)
#
# Layout (verified against retail data by step-index continuity, 100% of blocks):
#   36 bytes per channel per block; per channel header { s16 sample; u8 step index; u8 0 };
#   codes low nibble first, grouped 4 bytes per channel (L L L L R R R R ...);
#   output = header sample + 63 codes (the last code is padding).
use strict; use warnings;

my @step = (7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,
            157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,
            1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
            10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767);
my @idx  = (-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8);

sub decode {
    my ($data, $ch) = @_;
    my $bb = 36 * $ch;
    my @out;
    for (my $o = 0; $o + 4 * $ch < length($data); $o += $bb) {
        my $blk = substr($data, $o, $bb);
        my $codes = int(((length($blk) - 4 * $ch) * 2) / $ch);
        my $n = 1 + $codes; $n = 64 if $n > 64;
        my (@p, @i, @frames);
        for my $c (0 .. $ch - 1) {
            ($p[$c], $i[$c]) = unpack("sC", substr($blk, 4 * $c, 3));
            $i[$c] = 88 if $i[$c] > 88;
            $frames[0][$c] = $p[$c];
        }
        for my $s (1 .. $n - 1) {
            for my $c (0 .. $ch - 1) {
                my $q = $s - 1;
                my $byte = 4 * $ch + (($q >> 3) * 4 * $ch) + 4 * $c + (($q & 7) >> 1);
                my $nib = (ord(substr($blk, $byte, 1)) >> (($q & 1) * 4)) & 15;
                my $st = $step[$i[$c]];
                my $d = $st >> 3;
                $d += $st if $nib & 4; $d += $st >> 1 if $nib & 2; $d += $st >> 2 if $nib & 1;
                $d = -$d if $nib & 8;
                $p[$c] += $d; $p[$c] = 32767 if $p[$c] > 32767; $p[$c] = -32768 if $p[$c] < -32768;
                $i[$c] += $idx[$nib]; $i[$c] = 0 if $i[$c] < 0; $i[$c] = 88 if $i[$c] > 88;
                $frames[$s][$c] = $p[$c];
            }
        }
        push @out, pack("s<*", map { @$_ } @frames);
    }
    return join '', @out;
}

sub write_wav {
    my ($path, $pcm, $ch, $rate) = @_;
    open(my $w, ">:raw", $path) or die "write $path: $!";
    print $w "RIFF", pack("V", 36 + length $pcm), "WAVEfmt ", pack("VvvVVvv", 16, 1, $ch, $rate, $rate * 2 * $ch, 2 * $ch, 16),
             "data", pack("V", length $pcm), $pcm;
    close $w;
}

my $mode = shift // '';
if ($mode eq 'stream') {
    my ($in, $out) = @ARGV;
    die "usage: xbadpcm2wav.pl stream <file.wvs> <out.wav>\n" unless $in && $out;
    open(my $f, "<:raw", $in) or die "$in: $!"; local $/; my $d = <$f>; close $f;
    my ($bytes, $secs, $hz, $tag, $ch, $rate) = unpack("VffvvV", $d);
    die sprintf("%s: format 0x%04x is not Xbox ADPCM\n", $in, $tag) unless $tag == 0x69;
    write_wav($out, decode(substr($d, 32, $bytes), $ch), $ch, $rate);
    printf "%s: %d ch, %d Hz, %.2f s\n", $out, $ch, $rate, $secs;
} elsif ($mode eq 'bank') {
    my ($mst, $bank, $dir) = @ARGV;
    die "usage: xbadpcm2wav.pl bank <mst> <bank.wvb> <outdir>\n" unless $mst && $bank && $dir;
    open(my $f, "<:raw", $mst) or die "$mst: $!"; local $/; my $d = <$f>; close $f;
    my $p = index($d, "$bank\0"); die "$bank not in master file\n" if $p < 0;
    my ($off, $size) = unpack("V2", substr($d, $p + 20, 8));
    my $b = substr($d, $off, $size);
    my $nW = unpack("V", substr($b, 12, 4));
    my $fmtAt = 32 + 40 * $nW; my $dataAt = $fmtAt + 20 * $nW;
    mkdir $dir;
    for my $w (0 .. $nW - 1) {
        my ($name, $len, $wo) = unpack("Z12VV", substr($b, 32 + 40 * $w, 20));
        my ($tag, $ch, $rate) = unpack("vvV", substr($b, $fmtAt + 20 * $w, 8));
        next unless $tag == 0x69;
        write_wav("$dir/$name.wav", decode(substr($b, $dataAt + $wo, $len), $ch), $ch, $rate);
        print "$dir/$name.wav\n";
    }
} else {
    die "usage: xbadpcm2wav.pl stream <file.wvs> <out.wav> | bank <mst> <bank.wvb> <outdir>\n";
}
