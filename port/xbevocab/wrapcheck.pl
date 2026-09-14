#!/usr/bin/perl
# Replays wpr_system::_Init()'s screen-table checks against retail data, so
# wrapper (front end / in-game menu) load failures show up without a game run.
#
#   wrapcheck.pl <mettlearms_xb.mst> [wrappers$|igwrappers$]
#
# Loads the named compiled CSV plus every file in its "include" table, then
# for each of the 37 retail screens checks that the Xbox text/mesh/button
# tables exist and have whole elements (7, 5 and 6 fields) with the field
# types the loaders read.
use strict; use warnings;

my ($mst, $root) = @ARGV;
die "usage: wrapcheck.pl <mst> [wrappers\$|igwrappers\$]\n" unless $mst;
$root //= 'wrappers$';
open(my $F, "<:raw", $mst) or die "open $mst: $!";
my $d = do { local $/; <$F> }; close($F);

sub load_csv {
    my $name = shift;
    $name = lc $name;
    for (my $s = 0; ($s = index($d, "$name\0", $s)) >= 0; $s++) {
        # directory names are 4-aligned and not the tail of a longer name
        # ("wrappers$.csv" also ends "igwrappers$.csv")
        next if $s % 4 || ($s >= 4 && substr($d, $s-4, 4) =~ /^[a-z0-9_\$]{4}$/);
        my ($off, $size) = unpack("V2", substr($d, $s+20, 8));
        my $f = substr($d, $off, $size);
        my (undef, $nTables, $tabOfs) = unpack("V3", $f);
        my %t;
        for my $i (0 .. $nTables-1) {
            my ($keyOfs, undef, $nFields, undef, $fieldOfs) = unpack("VVvvV", substr($f, $tabOfs + $i*16, 16));
            my $e = index($f, "\0", $keyOfs); my $key = lc substr($f, $keyOfs, $e-$keyOfs);
            my @fields;
            for my $j (0 .. $nFields-1) {
                my ($type, $v) = unpack("V2", substr($f, $fieldOfs + $j*12, 12));
                my $val;
                if ($type == 0) { my $z = index($f, "\0", $v); $val = substr($f, $v, $z-$v); }
                elsif ($type == 1) { $val = unpack("f", pack("V", $v)); }
                else { $val = '<w>'; }
                push @fields, [$type, $val];
            }
            push @{$t{$key}}, \@fields unless exists $t{$key};
        }
        return \%t;
    }
    return undef;
}

my $main = load_csv("$root.csv") or die "$root.csv not found\n";
my %tables = %$main;
if (my $inc = $main->{include}) {
    for my $fld (@{$inc->[0]}) {
        my $sub = load_csv("$fld->[1].csv");
        unless ($sub) { print "include '$fld->[1].csv' missing\n"; next; }
        for my $k (keys %$sub) { $tables{$k} //= $sub->{$k}; }
    }
}

my $names = $tables{screen_table_names} or die "no screen_table_names\n";
$names = $names->[0];
printf "%s: screen_table_names has %d fields\n", $root, scalar @$names;
my $problems = 0;
my %want = (text => [7, [ [2,1], [0], [0], [1], [1], [1], [1] ]], mesh => [5, [ [0], [1], [1], [1], [1] ]], button => [6, [ [2,0], [0], [1], [1], [1], [1] ]]);
for my $scr (0 .. int(@$names / 6) - 1) {
    for my $kind (['text', 0], ['mesh', 2], ['button', 4]) {
        my $tn = $names->[$scr*6 + $kind->[1]][1];
        next if lc $tn eq 'null';
        my $t = $tables{lc $tn};
        unless ($t) { next; }   # missing tables are allowed (no elements)
        my @f = @{$t->[0]};
        my ($per, $types) = @{$want{$kind->[0]}};
        if (@f == 0 || @f % $per) {
            printf "  screen %2d %-6s '%s': %d fields, not a multiple of %d\n", $scr, $kind->[0], $tn, scalar @f, $per;
            $problems++; next;
        }
        for my $i (0 .. $#f) {
            my $ok = grep { $_ == $f[$i][0] } @{$types->[$i % $per]};
            unless ($ok) {
                printf "  screen %2d %-6s '%s': field %d type %d unexpected\n", $scr, $kind->[0], $tn, $i, $f[$i][0];
                $problems++; last;
            }
            my $bad = ($kind->[0] eq 'button' && $i % $per == 1 && $f[$i][1] !~ /^[ABXY]/i)
                   || ($kind->[0] eq 'text' && $i % $per == 1 && $f[$i][1] !~ /^[LRC]/i)
                   || ($kind->[0] eq 'text' && $i % $per == 2 && $f[$i][1] !~ /^[TSRKMHIAB]/i);
            if ($bad) {
                printf "  screen %2d %-6s '%s': field %d has unknown code '%s'\n", $scr, $kind->[0], $tn, $i, $f[$i][1];
                $problems++; last;
            }
            if ($kind->[0] eq 'mesh' && $i % $per == 0 && !grep { lc $_->[1] eq lc $f[$i][1] } @{$tables{meshes}[0]}) {
                printf "  screen %2d mesh '%s': mesh '%s' not in the meshes table (drawn without it)\n", $scr, $tn, $f[$i][1];
            }
        }
    }
}
for my $k (qw(xb_textures gc_textures meshes common_phrases xb_phrases music sound_fx_bank sounds controller_configs)) {
    printf "  table %-20s %s\n", $k, $tables{$k} ? scalar(@{$tables{$k}[0]}) . " fields" : "MISSING";
}
print $problems ? "$problems problem(s)\n" : "screen tables OK\n";
# any further arguments name tables to print (after includes are merged)
for my $k (@ARGV[2 .. $#ARGV]) {
    my $t = $tables{lc $k};
    unless ($t) { print "$k: MISSING\n"; next; }
    my @f = @{$t->[0]};
    printf "%s (%d): %s\n", $k, scalar @f, join(", ", map { $_->[0] == 1 ? sprintf("%g", $_->[1]) : "\"$_->[1]\"" } @f);
}
