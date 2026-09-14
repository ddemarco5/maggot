#!/usr/bin/perl
# Compares FGameData vocabulary tables in this source tree against the ones
# compiled into the retail Xbox XBE, entry by entry.
#
#   vocabcmp.pl <default.xbe> <src-root> <TableName> [<TableName>...]
#   vocabcmp.pl <default.xbe> <src-root> --all
#
# The source side is expanded properly: #define macros (object- and function-
# like) and enum constants are read from the headers, so a macro such as
# EPROJ_ARROW_STATICPARAMS_GAMEDATA_VOCAB counts as the eight entries it really
# is. Hand counting got that wrong once (rivet "drift" that was not drift).
#
# Per entry it reports:
#   flags/size mismatch  -> structural: the retail loader writes something else
#   min/max mismatch     -> soft: may just be F32_DATATABLE enum drift
use strict; use warnings;
use File::Find;

my ($xbe, $root, @tables) = @ARGV;
die "usage: vocabcmp.pl <default.xbe> <src-root> (<TableName>...|--all)\n"
    unless $xbe && $root && @tables;

#---------------------------------------------------------------------------
# Retail side
#---------------------------------------------------------------------------
open(my $F, "<:raw", $xbe) or die "open $xbe: $!";
my $d = do { local $/; <$F> }; close($F);
die "not an XBE\n" unless substr($d,0,4) eq "XBEH";
my $base   = unpack("V", substr($d,0x104,4));
my $nSect  = unpack("V", substr($d,0x11C,4));
my $sectVA = unpack("V", substr($d,0x120,4));
my @sect;
for my $i (0 .. $nSect-1) {
    my $o = ($sectVA - $base) + $i*0x38;
    my (undef,$va,$vsize,$raw,$rsize) = unpack("V5", substr($d,$o,20));
    push @sect, { va=>$va, vsize=>$vsize, raw=>$raw, rsize=>$rsize };
}
sub va2off { my $va=shift;
    for my $s (@sect) { return $s->{raw} + ($va - $s->{va}) if $va >= $s->{va} && $va < $s->{va}+$s->{vsize}; }
    return undef; }
sub off2va { my $off=shift;
    for my $s (@sect) { return $s->{va} + ($off - $s->{raw}) if $off >= $s->{raw} && $off < $s->{raw}+$s->{rsize}; }
    return undef; }

# Returns every distinct candidate as [rows, destBytes, vocabVA]; rows is an
# arrayref of [flags,size,min,max]. A name shared by several map tables yields
# several candidates.
sub retail_tables {
    my $name = shift;
    my (@cand, %seen);
    my $pos = 0;
    while ((my $strOff = index($d, "$name\0", $pos)) >= 0) {
        $pos = $strOff + 1;
        # must be a whole string, not the tail of a longer one
        next if $strOff > 0 && substr($d, $strOff-1, 1) ne "\0";
        my $strVA = off2va($strOff) // next;
        my $needle = pack("V", $strVA);
        my $p = 0;
        while ((my $hit = index($d, $needle, $p)) >= 0) {
            $p = $hit + 1;
            my ($vocabVA, $nBytes) = unpack("V2", substr($d, $hit+4, 8));
            my $vo = va2off($vocabVA) // next;
            my @rows;
            my $ok = 0;
            for my $i (0 .. 399) {
                my ($flags,$size,$min,$max) = unpack("VvCC", substr($d, $vo + $i*8, 8));
                my $t = $flags & 0xFF;
                if ($t == 3) { $ok = 1; last; }
                last if $t > 3;
                push @rows, [$flags,$size,$min,$max];
            }
            push @cand, [\@rows, $nBytes, $vocabVA] if $ok && @rows && !$seen{$vocabVA}++;
        }
    }
    return @cand;
}

sub count_struct_diffs {
    my ($s, $r) = @_;
    my $n = @$s > @$r ? @$s : @$r; my $bad = 0;
    for my $i (0 .. $n-1) {
        $bad++ if !$s->[$i] || !$r->[$i] || $s->[$i][0] != $r->[$i][0] || $s->[$i][1] != $r->[$i][1];
    }
    return $bad;
}

#---------------------------------------------------------------------------
# Source side: macros and enums
#---------------------------------------------------------------------------
my (%objMacro, %fnMacro, %enum, @cppFiles);

# One pass, so a "/*" inside a // comment or a string cannot swallow the file.
sub strip_comments { my $s = shift;
    $s =~ s{("(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')|//[^\n]*|/\*.*?\*/}{defined $1 ? $1 : ' '}gse;
    return $s; }

find(sub {
    return unless -f $_;
    my $path = $File::Find::name;
    push @cppFiles, $path if /\.cpp$/i;
    return unless /\.(h|hpp|cpp)$/i;
    open(my $h, "<", $_) or return;
    my $txt = do { local $/; <$h> }; close($h);
    $txt =~ s/\r//g;
    $txt =~ s/\\\n/ /g;                    # join continuations
    $txt = strip_comments($txt);
    for my $line (split /\n/, $txt) {
        next unless $line =~ /^\s*#\s*define\s+(\w+)(\(([^)]*)\))?\s*(.*)$/;
        my ($n, $hasArgs, $args, $body) = ($1, $2, $3, $4);
        if (defined $hasArgs) {
            my @a = map { s/^\s+|\s+$//gr } split /,/, $args;
            $fnMacro{$n} //= [\@a, $body];
        } else {
            $objMacro{$n} //= $body;
        }
    }
    # enum constants (sequential)
    while ($txt =~ /\benum\b[^{;]*\{(.*?)\}/gs) {
        my $body = $1; my $next = 0;
        for my $item (split /,/, $body) {
            $item =~ s/^\s+|\s+$//g;
            next unless $item =~ /^(\w+)\s*(?:=\s*(.+))?$/;
            my ($n, $e) = ($1, $2);
            if (defined $e) {
                my $v = eval_expr($e);
                next unless defined $v;
                $next = $v;
            }
            $enum{$n} //= $next;
            $next++;
        }
    }
}, $root);

my %sizeofType = (
    'f32'=>4, 'u32'=>4, 's32'=>4, 'BOOL'=>4, 'int'=>4, 'float'=>4, 'u16'=>2, 's16'=>2,
    'u8'=>1, 's8'=>1, 'char'=>1, 'BOOL8'=>1, 'CFVec3'=>12, 'CFVec3A'=>16, 'CFColorRGB'=>12,
    'CFColorRGBA'=>16,
);
my %unknownSizeof;

sub eval_expr {
    my $e = shift;
    $e =~ s/\bsizeof\s*\(\s*([^)]*?)\s*\)/sizeof_of($1)/ge;
    $e =~ s/\(\s*(?:u32|s32|u16|u8|int)\s*\)//g;       # casts
    $e =~ s/\b(0x[0-9a-fA-F]+|\d+)[uUlL]+\b/$1/g;
    $e =~ s/\b([A-Za-z_]\w*)\b/exists $enum{$1} ? $enum{$1} : "\x01$1\x01"/ge;
    return undef if $e =~ /\x01/;
    return undef if $e =~ /[^0-9a-fA-FxX\s\|\&\+\-\*\/\(\)<>~]/;
    my $v = eval $e;
    return defined $v ? ($v & 0xFFFFFFFF) : undef;
}
sub sizeof_of { my $t = shift;
    return 4 if $t =~ /\*/;
    $t =~ s/^\s*(const|struct|class)\s+//;
    return $sizeofType{$t} if exists $sizeofType{$t};
    return 4 if $t =~ /(Handle_t|_t)$/;                  # handles/typedefs are u32 or pointers here
    $unknownSizeof{$t}++;
    return 4;
}

# Expand macros in a token stream until stable.
sub expand {
    my $s = shift;
    for my $pass (1 .. 50) {
        my $changed = 0;
        my $out = '';
        while ($s =~ /\G(.*?)\b([A-Za-z_]\w*)\b/gcs) {
            $out .= $1;
            my $id = $2;
            if (exists $fnMacro{$id}) {
                my $save = pos($s);
                if ($s =~ /\G\s*\(/gc) {
                    # collect balanced args
                    my $depth = 1; my $arg = ''; my @args;
                    while ($depth > 0 && $s =~ /\G(.)/gcs) {
                        my $c = $1;
                        if ($c eq '(') { $depth++; $arg .= $c; }
                        elsif ($c eq ')') { $depth--; $arg .= $c if $depth > 0; }
                        elsif ($c eq ',' && $depth == 1) { push @args, $arg; $arg = ''; }
                        else { $arg .= $c; }
                    }
                    push @args, $arg;
                    my ($params, $body) = @{$fnMacro{$id}};
                    my %map; @map{@$params} = map { s/^\s+|\s+$//gr } @args;
                    (my $b = $body) =~ s/\b([A-Za-z_]\w*)\b/exists $map{$1} ? $map{$1} : $1/ge;
                    $out .= " $b ";
                    $changed = 1;
                    next;
                }
                pos($s) = $save;
                $out .= $id;
            } elsif (exists $objMacro{$id} && $objMacro{$id} ne '') {
                $out .= " $objMacro{$id} ";
                $changed = 1;
            } else {
                $out .= $id;
            }
        }
        $out .= substr($s, pos($s) // 0);
        $s = $out;
        last unless $changed;
    }
    return $s;
}

# Index: map-table name -> [file, vocab identifier]
my %tableIndex;
my %fileText;
for my $f (@cppFiles) {
    open(my $h, "<", $f) or next;
    my $t = do { local $/; <$h> }; close($h);
    $t =~ s/\r//g;
    $t = strip_comments($t);
    $fileText{$f} = $t;
    while ($t =~ /FGameDataMap_t\s+[\w:]+\s*\[\s*\]\s*=\s*\{(.*?)\};/gs) {
        my $mb = $1;
        while ($mb =~ /"([^"]+)"\s*,\s*([\w:]+)\s*,/g) {
            my ($n, $id) = ($1, $2);
            push @{$tableIndex{$n}}, [$f, $id]
                unless grep { $_->[0] eq $f && $_->[1] eq $id } @{$tableIndex{$n} // []};
        }
    }
}

sub source_table {
    my ($f, $ident) = @_;
    (my $short = $ident) =~ s/.*:://;
    my $re = qr/FGameData_TableEntry_t\s+(?:[\w]+::)?\Q$short\E\s*\[\s*\]\s*=\s*\{(.*?)\};/s;
    my $body;
    if ($fileText{$f} =~ $re) { $body = $1; }
    else {
        # vocab defined in another translation unit (e.g. shared bot tables)
        my @hits = grep { $fileText{$_} =~ $re } sort keys %fileText;
        return (undef, "vocab '$short' not found") unless @hits;
        return (undef, "vocab '$short' defined in several files: @hits") if @hits > 1;
        $fileText{$hits[0]} =~ $re; $body = $1;
    }
    return parse_body($body);
}

sub parse_body {
    my $body = shift;
    my @pp = ($body =~ /^\s*#\s*(\w+)/mg);
    $body =~ s/^\s*#[^\n]*$//mg;
    $body = expand($body);
    my @tok = grep { /\S/ } map { s/^\s+|\s+$//gr } split /,/, $body;
    my @rows; my $i = 0;
    while ($i + 3 < @tok + 3) {
        my @q = @tok[$i .. $i+3]; $i += 4;
        last unless defined $q[0];
        my @v = map { defined $_ ? eval_expr($_) : undef } @q;
        if (!defined $v[0]) { return (undef, "cannot evaluate: '$q[0]'"); }
        last if ($v[0] & 0xFF) == 3;
        for (1..3) { $v[$_] = -1 unless defined $v[$_]; }
        push @rows, \@v;
    }
    return (\@rows, @pp ? "preprocessor lines in table: @pp" : undef);
}

#---------------------------------------------------------------------------
# Compare
#---------------------------------------------------------------------------
if ($tables[0] eq '--unmapped') {
    # Vocab tables not reached through any FGameDataMap_t (read with
    # fgamedata_GetTableData*, e.g. debris groups, difficulty, decals). There is
    # no name to anchor on, so the XBE is searched for the source table's leading
    # flags/size bytes and the closest complete table is compared.
    my %mapped;
    for my $n (keys %tableIndex) { for my $s (@{$tableIndex{$n}}) { (my $id = $s->[1]) =~ s/.*:://; $mapped{"$s->[0]|$id"} = 1; $mapped{"*|$id"} = 1; } }
    my @found;
    for my $f (sort keys %fileText) {
        # Bodies are captured in place: a file may define two tables with the same
        # member name in different classes (fdebris.cpp, fexplosion.cpp).
        while ($fileText{$f} =~ /FGameData_TableEntry_t\s+(?:\w+::)?(\w+)\s*\[\s*\]\s*=\s*\{(.*?)\};/gs) {
            my ($id, $body) = ($1, $2);
            next if $mapped{"$f|$id"} || $mapped{"*|$id"};
            push @found, [$f, $id, $body];
        }
    }
    my $summary = '';
    for my $src (@found) {
        (my $rel = $src->[0]) =~ s/^\Q$root\E[\/\\]?//;
        my ($srows, $note) = parse_body($src->[2]);
        unless ($srows && @$srows) { $summary .= sprintf "%-34s %-34s %s\n", $src->[1], $rel, $note // 'not parsed'; next; }
        my $lead = @$srows < 4 ? scalar @$srows : 4;
        my $re = join '', map { quotemeta(pack("Vv", $srows->[$_][0], $srows->[$_][1])) . '..' } 0 .. $lead-1;
        my (@cand, %seen);
        while ($d =~ /$re/gs) {
            my $off = $-[0];
            pos($d) = $off + 1;
            next if $off % 4;
            # Must start a table, not sit inside a longer one: a retail table
            # with an extra leading entry otherwise "matches" 8 bytes in (this
            # hid retail's sixth materials.csv float).
            if ($off >= 8) {
                my ($pf, $ps) = unpack("Vv", substr($d, $off - 8, 6));
                my $pt = $pf & 0xFF;
                next if $pt <= 2 && $ps >= 1 && $ps <= 64 && ($pf & 0xFC000000) == ($pf & 0xFC000000);
            }
            my @rows; my $ok = 0;
            for my $i (0 .. 399) {
                my ($flags,$size,$min,$max) = unpack("VvCC", substr($d, $off + $i*8, 8));
                if (($flags & 0xFF) == 3) { $ok = 1; last; }
                last if ($flags & 0xFF) > 3;
                push @rows, [$flags,$size,$min,$max];
            }
            push @cand, [\@rows, $off] if $ok;
        }
        unless (@cand) { $summary .= sprintf "%-34s %-34s src=%-3d not located (leading %d entries)\n", $src->[1], $rel, scalar @$srows, $lead; next; }
        @cand = sort { count_struct_diffs($srows, $a->[0]) <=> count_struct_diffs($srows, $b->[0]) } @cand;
        my ($rrows, $off) = @{$cand[0]};
        my $hard = count_struct_diffs($srows, $rrows);
        my $soft = 0;
        for my $i (0 .. $#$srows) { next unless $rrows->[$i]; $soft++ if $srows->[$i][0] == $rrows->[$i][0] && $srows->[$i][1] == $rrows->[$i][1] && ($srows->[$i][2] != $rrows->[$i][2] || $srows->[$i][3] != $rrows->[$i][3]); }
        $summary .= sprintf "%-34s %-34s src=%-3d retail=%-3d %s @%d%s\n", $src->[1], $rel, scalar @$srows, scalar @$rrows,
            ($hard ? "STRUCT MISMATCH x$hard" : $soft ? "match (range diffs x$soft)" : "MATCH"), $off,
            (@cand > 1 ? sprintf("  [%d candidates]", scalar @cand) : '');
        if ($hard || $soft) {
            print "== $src->[1] ($rel) retail offset $off\n";
            my $n = @$srows > @$rrows ? @$srows : @$rrows;
            for my $i (0 .. $n-1) {
                my ($s, $r) = ($srows->[$i], $rrows->[$i]);
                my $fmt = sub { my $x = shift; $x ? sprintf("0x%08x sz=%-2d %3d..%-3d", @$x) : sprintf("%-30s", "-") };
                my $mark = (!$s || !$r || $s->[0] != $r->[0] || $s->[1] != $r->[1]) ? '  <== STRUCT' : ($s->[2] != $r->[2] || $s->[3] != $r->[3]) ? '  <- range' : '';
                printf "  [%2d] %s | %s%s\n", $i, $fmt->($s), $fmt->($r), $mark;
            }
            print "\n";
        }
    }
    print "---- unmapped summary ----\n$summary";
    exit 0;
}

if ($tables[0] eq '--all') {
    # One table name per distinct vocab. Prefer the longest name: short generic
    # names ("Info", "Weapon") are more likely to anchor on an unrelated string.
    my %byVocab;
    for my $n (keys %tableIndex) {
        for my $src (@{$tableIndex{$n}}) {
            my $key = join '|', @$src;
            my $cur = $byVocab{$key};
            $byVocab{$key} = [$n, $src]
                if !defined $cur || length($n) > length($cur->[0]) || (length($n) == length($cur->[0]) && $n lt $cur->[0]);
        }
    }
    @tables = sort { $a->[0] cmp $b->[0] || $a->[1][0] cmp $b->[1][0] } values %byVocab;
} else {
    @tables = map { my $n = $_; $tableIndex{$n} ? (map { [$n, $_] } @{$tableIndex{$n}}) : ([$n, undef]) } @tables;
}

my @type = ('STR','FLT','WST','END');
my $summary = '';
for my $entry (@tables) {
    my ($name, $src) = @$entry;
    unless ($src) { $summary .= sprintf "%-28s  not found in source\n", $name; next; }
    (my $rel = $src->[0]) =~ s/^\Q$root\E[\/\\]?//;
    my ($srows, $note) = source_table(@$src);
    unless ($srows) { $summary .= sprintf "%-28s  %s: %s\n", $name, $rel, $note // 'vocab not parsed'; next; }
    my @cand = retail_tables($name);
    unless (@cand) { $summary .= sprintf "%-28s  %-34s src=%-3d retail=?   not located in XBE\n", $name, $rel, scalar @$srows; next; }
    @cand = sort { count_struct_diffs($srows, $a->[0]) <=> count_struct_diffs($srows, $b->[0]) } @cand;
    my ($rrows, $rbytes) = @{$cand[0]};
    if (@cand > 1) { $note = ($note ? "$note; " : '') . sprintf("name anchors %d retail tables, closest shown", scalar @cand); }

    my ($hard, $soft) = (0, 0);
    my @lines;
    my $n = @$srows > @$rrows ? @$srows : @$rrows;
    for my $i (0 .. $n-1) {
        my $s = $srows->[$i]; my $r = $rrows->[$i];
        my $fmt = sub { my $x = shift; return sprintf("%-38s", "-") unless $x;
            sprintf "%s 0x%08x sz=%-2d %3d..%-3d", $type[$x->[0]&0xFF] // '???', @$x; };
        my $mark = '';
        if (!$s || !$r || $s->[0] != $r->[0] || $s->[1] != $r->[1]) { $mark = '  <== STRUCT'; $hard++; }
        elsif ($s->[2] != $r->[2] || $s->[3] != $r->[3]) { $mark = '  <- range'; $soft++; }
        push @lines, sprintf "  [%2d] %s | %s%s\n", $i, $fmt->($s), $fmt->($r), $mark;
    }
    my $status = $hard ? "STRUCT MISMATCH x$hard" : $soft ? "match (range diffs x$soft)" : "MATCH";
    $summary .= sprintf "%-28s  %-34s src=%-3d retail=%-3d %s%s\n", $name, $rel, scalar @$srows, scalar @$rrows, $status,
        $note ? "  [$note]" : '';
    if (@tables == 1 || $hard) {
        print "== $name ($rel) retail destBytes=$rbytes\n";
        print "       source                                 | retail\n";
        print @lines;
        print "\n";
    }
}
print "---- summary ----\n$summary";
print "unknown sizeof types (assumed 4): ", join(', ', sort keys %unknownSizeof), "\n" if %unknownSizeof;
