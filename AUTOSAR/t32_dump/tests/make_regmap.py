"""Builds regmap_tc3xx.csv from Infineon's public iLLD register headers. Needed only to add a chip.

  python make_regmap.py <folder>    with <folder>/<chip>/*.h, for example TC37x/IfxPort_reg.h
"""
import collections, csv, pathlib, re, sys

# Lauterbach's TC39x file does not have OUT and ESR of P40/P41, nor PCSR of most ports, so the script must not read them
KEEP = re.compile(r'(P\d\d_(IN|IOCR\d+|PDR\d|PDISC)|P[0-3]\d_(OUT|ESR)|P3[34]_PCSR|QSPI\d_(CLC|STATUS1?|BACON|GLOBALCON1?|PISEL|SSOC|ECON\d)|'
                  r'SRC_QSPI\d_(TX|RX|ERR|PT|U)|DMA_(CLC|ME\d_(ERRSR|SR)|TSR\d{1,3}|CH\d+_(SADR|DADR|ADICR|CHCFGR|CHCSR))|'
                  r'SCU_(CHIPID|RSTSTAT|RSTCON|TRAPSTAT|WDTS_SR|WDTCPU\d_SR)|CPU\d_(DSTR|DATR|DEADD|PSTR))$')
DEF = re.compile(r'#define (\w+) .*?\(\*\(volatile \w+\*\)(0x[0-9A-Fa-f]+)u\)')

def main(folder):
    found = collections.defaultdict(set)
    for chip in sorted(p for p in pathlib.Path(folder).iterdir() if p.is_dir()):
        for header in chip.glob('*.h'):
            for name, address in DEF.findall(header.read_text(encoding='latin-1')):
                name = re.sub(r'^SRC_QSPI_(QSPI\d)_', r'SRC_\1_', name)
                if KEEP.match(name):
                    found[name, int(address, 16)].add(chip.name)
    names = [n for n, _ in found]
    assert len(names) == len(set(names)), 'one register name with two addresses'
    out = pathlib.Path(__file__).with_name('regmap_tc3xx.csv')
    with out.open('w', newline='') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(['name', 'address', 'chips'])
        for (name, address), chips in sorted(found.items(), key=lambda x: x[0][1]):
            w.writerow([name, f'0x{address:08X}', ' '.join(sorted(chips))])
    print(out, len(found), 'registers')

main(sys.argv[1])
