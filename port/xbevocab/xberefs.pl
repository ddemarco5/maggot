#!/usr/bin/perl
# Lists the string references in retail code around the code that references
# a given string - a cheap way to see what a retail function loads without a
# disassembler.
#
#   xberefs.pl <default.xbe> <string> [bytes-before] [bytes-after]
#
# Finds every 32-bit immediate/displacement equal to the string's address,
# then prints, in code order, each other 4-byte value in the window that
# points at a printable C string (push imm32, mov reg,imm32, etc.).
use strict; use warnings;

my ($xbe, $want, $before, $after) = @ARGV;
die "usage: xberefs.pl <xbe> <string> [before] [after]\n" unless $xbe && defined $want;
$before = defined $before ? oct($before) : 0x200; $after = defined $after ? oct($after) : 0x400;
open(my $F, "<:raw", $xbe) or die "open $xbe: $!";
my $d = do { local $/; <$F> }; close($F);
die "not an XBE\n" unless substr($d,0,4) eq "XBEH";
my $base   = unpack("V", substr($d,0x104,4));
my $nSect  = unpack("V", substr($d,0x11C,4));
my $sectVA = unpack("V", substr($d,0x120,4));
my @sect;
for my $i (0 .. $nSect-1) {
    my $o = ($sectVA - $base) + $i*0x38;
    my ($flags,$va,$vsize,$raw,$rsize,$nameVA) = unpack("V6", substr($d,$o,24));
    push @sect, { flags=>$flags, va=>$va, vsize=>$vsize, raw=>$raw, rsize=>$rsize };
}
sub va2off { my $va=shift; for my $s (@sect) { return $s->{raw} + ($va - $s->{va}) if $va >= $s->{va} && $va < $s->{va}+$s->{rsize}; } return undef; }
sub off2va { my $off=shift; for my $s (@sect) { return $s->{va} + ($off - $s->{raw}) if $off >= $s->{raw} && $off < $s->{raw}+$s->{rsize}; } return undef; }
sub cstr { my $va = shift; my $o = va2off($va); return undef unless defined $o;
    my $e = index($d, "\0", $o); return undef if $e < 0 || $e - $o > 80 || $e - $o < 2;
    my $s = substr($d, $o, $e-$o); return $s =~ /^[ -~]+$/ ? $s : undef; }

my @targets;
for (my $s = 0; ($s = index($d, "$want\0", $s)) >= 0; $s++) {
    next if $s > 0 && substr($d, $s-1, 1) ne "\0";
    my $va = off2va($s); push @targets, $va if defined $va;
}
die "'$want' not found\n" unless @targets;
for my $tva (@targets) {
    my $p = pack("V", $tva);
    for (my $r = 0; ($r = index($d, $p, $r)) >= 0; $r++) {
        my $rva = off2va($r) // 0;
        printf "== reference to '%s' (VA %08x) at VA %08x\n", $want, $tva, $rva;
        my $lo = $r - $before; $lo = 0 if $lo < 0;
        my $last = -1;
        for (my $i = $lo; $i < $r + $after; $i++) {
            my $v = unpack("V", substr($d, $i, 4));
            my $s = cstr($v);
            next unless defined $s;
            next if $i < $last + 4;
            my $op = sprintf("%02x", ord(substr($d, $i-1, 1)));
            printf "  %08x [%s] %s%s\n", off2va($i) // 0, $op, $s, $i == $r ? "   <==" : "";
            $last = $i;
        }
    }
}
