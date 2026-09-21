#!/usr/bin/env python3
"""Lists tables the game asks retail's data for that retail doesn't ship.

    mapsweep.py <mst> <src-root>

vocabcmp.pl checks each table's *fields* against the retail XBE. This checks
that each table *exists*: for every fgamedata_ReadFileUsingMap() in App/ma it
reads the map's table names and the CSV it loads, and asks csvdump.pl which
tables that CSV has in the master file. fgamedata_ReadFileUsingMap() skips a
table it cannot find without a word, so the destination keeps whatever it held
- usually zeroes, which is how retail cutting BlasterMil left every blaster
unbuildable (a NULL mesh name) and failed level 3's load.

Loads whose file name is built at run time are listed as unresolved. Table
names inside comments are picked up too, so check a hit against the source.
"""

import io
import os
import re
import subprocess
import sys


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    mst, root = argv[1], argv[2]
    csvdump = os.path.join(root, 'port', 'xbevocab', 'csvdump.pl')
    app = os.path.join(root, 'App', 'ma')

    loads = []
    for name in sorted(os.listdir(app)):
        if not name.endswith('.cpp'):
            continue
        text = io.open(os.path.join(app, name), 'rb').read().decode('latin-1')
        consts = dict(re.findall(r'(\w+)\s*(?:\[\s*\])?\s*=\s*"([^"]+\.csv)"', text, re.I))
        consts.update(re.findall(r'#define\s+(\w+)\s+"([^"]+\.csv)"', text, re.I))
        for m in re.finditer(r'fgamedata_ReadFileUsingMap\s*\(\s*([\w:]+)\s*,\s*([^)]+?)\s*\)', text):
            map_name, file_expr = m.group(1).split('::')[-1], m.group(2).strip()
            literal = re.match(r'^"([^"]+)"$', file_expr)
            csv = literal.group(1) if literal else consts.get(file_expr)
            body = re.search(re.escape(map_name) + r'\s*\[\s*\]\s*=\s*\{(.*?)\n\s*\}\s*;', text, re.S)
            tables = re.findall(r'^\s*"([^"]+)"\s*,', body.group(1), re.M) if body else None
            loads.append((name, map_name, csv, tables))

    shipped = {}
    def tables_in(csv):
        if csv not in shipped:
            out = subprocess.run(['perl', csvdump, mst, csv], capture_output=True, text=True, errors='replace').stdout
            shipped[csv] = set(l.split()[0].lower() for l in out.splitlines() if l.strip() and not l[0].isspace())
        return shipped[csv]

    unresolved = []
    for name, map_name, csv, tables in loads:
        if not csv or tables is None:
            unresolved.append('%s:%s' % (name, map_name))
            continue
        have = tables_in(csv)
        if not have:
            print('NO FILE  %-22s %s is not in the master file' % (name, csv))
            continue
        missing = [t for t in tables if t.lower() not in have]
        if missing:
            print('MISSING  %-22s %-18s %s' % (name, csv, ', '.join(missing)))
    print('%d loads checked; unresolved (file name built at run time): %s' % (len(loads), ', '.join(unresolved) or 'none'))


if __name__ == '__main__':
    main(sys.argv)
