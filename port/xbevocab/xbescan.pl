#!/usr/bin/perl
# Scans an XBE for FGameData vocabulary arrays by shape, for tables that are not
# reachable through a named FGameDataMap_t (collectables walk every table in
# their CSV, so there is no table-name string to anchor on).
#
# Entry = { u32 nFlags; u16 nBytesForData; u8 uMin; u8 uMax; }  (8 bytes)
# type  = nFlags & 0xFF : 0=STRING 1=FLOAT 2=WIDESTRING 3=end
#
# usage: xbescan.pl <default.xbe> [signature]     e.g. SFFFSSSSSSFF
use strict; use warnings;

my ($xbe, $want) = @ARGV;
die "usage: xbescan.pl <default.xbe> [signature]\n" unless $xbe;

open(my $F, "<:raw", $xbe) or die "open: $!";
my $d = do { local $/; <$F> }; close($F);
my $len = length($d);
my @ch = ('S','F','W');

my %seen;
for (my $off = 0; $off + 8 <= $len; $off += 4) {
    my $sig = '';
    my $p = $off;
    my $ok = 1;

    while ($p + 8 <= $len) {
        my ($flags,$size,$min,$max) = unpack("VvCC", substr($d,$p,8));
        my $t = $flags & 0xFF;
        last if $t == 3;                       # terminator
        if ($t > 3 || $size == 0 || $size > 64 || $min > 40 || $max > 40) { $ok = 0; last; }
        $sig .= $ch[$t];
        $p += 8;
        last if length($sig) > 120;
    }

    next unless $ok;
    next if length($sig) < 6;
    next if $sig !~ /[SW]/;                     # all-float runs are usually noise
    next if defined($want) && $sig ne $want;

    # Skip overlapping restatements of a run we already reported.
    next if $seen{$sig}++ && !defined($want);
    printf "offset %8d  len %3d  %s\n", $off, length($sig), $sig;
}
