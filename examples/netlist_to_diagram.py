#!/usr/bin/env python3
"""
netlist_to_diagram.py — visualize an S-expression netlist (.net) as a graph.

Usage:
    python netlist_to_diagram.py bldc_motor_ecu.net

Outputs (next to the input file):
    <name>.mmd        Mermaid graph  -> paste into https://mermaid.live or VS Code preview
    <name>.dot        Graphviz DOT   -> `dot -Tsvg <name>.dot -o <name>.svg` (if graphviz installed)

The diagram is MCU-centric: the highest-connectivity chip is placed at the hub,
and nets are grouped/colored by inferred bus type (power, SPI, CAN, LIN, PWM, ADC...).
"""
import re
import sys
from pathlib import Path
from collections import defaultdict

# --- bus classification from net name ----------------------------------------
BUS_RULES = [
    ("power",  r"VBAT|KL30|KL15|VDD|VCC|V1|V2|V3V3|V5|GND|VSS"),
    ("reset",  r"RST|RES|NRES|PORST|WDI|WDO"),
    ("spi",    r"SPI|SCK|MOSI|MISO|_CSn|SCSN|nSCS|CSQ"),
    ("i2c",    r"I2C|SDA|SCL"),
    ("can",    r"CAN"),
    ("lin",    r"LIN"),
    ("uart",   r"UART|TXD|RXD|\bTX\b|\bRX\b"),
    ("pwm",    r"PWM|FTM|TIM"),
    ("adc",    r"ADC|ISENSE|VTEMP|\bAN\b|AIN"),
    ("clock",  r"XTAL|EXTAL|OSC|CLK"),
    ("debug",  r"SWD|JTAG|TCK|TMS|TDI|TDO"),
    ("status", r"FAULT|DIAG|ENABLE|\bEN\b|INT|IRQ"),
]
BUS_COLOR = {
    "power": "#ffd6d6", "reset": "#ffb3b3", "spi": "#d6e4ff", "i2c": "#d6e4ff",
    "can": "#d6ffd6", "lin": "#e6ffd6", "uart": "#e6ffd6", "pwm": "#fff2cc",
    "adc": "#f0d6ff", "clock": "#e0e0e0", "debug": "#e0e0e0", "status": "#ffe6cc",
    "other": "#f5f5f5",
}

def classify(net_name):
    for bus, pat in BUS_RULES:
        if re.search(pat, net_name, re.I):
            return bus
    return "other"

# --- parse the S-expression netlist -------------------------------------------
def parse(text):
    comps = {}   # ref -> value
    for ref, value in re.findall(r'\(comp\s+\(ref\s+(\S+)\)\s+\(value\s+([^)]+)\)', text):
        comps[ref] = value.strip().strip('"')

    # Robust net extraction: split on each `(net (name "...")` marker, then pull
    # every (node (ref ..)(pin ..)) out of that chunk regardless of paren nesting.
    nets = {}    # net_name -> list[(ref, pin)]
    chunks = re.split(r'\(net\s+\(name\s+"', text)[1:]
    for chunk in chunks:
        name = chunk.split('"', 1)[0]
        nodes = re.findall(r'\(node\s+\(ref\s+(\S+)\)\s+\(pin\s+([^)]+)\)', chunk)
        nets[name] = [(r, p.strip()) for r, p in nodes]
    return comps, nets

# --- find the hub (most-connected component) ----------------------------------
def find_hub(nets):
    deg = defaultdict(int)
    for nodes in nets.values():
        for ref, _ in nodes:
            deg[ref] += 1
    return max(deg, key=deg.get) if deg else None

# --- emit Mermaid -------------------------------------------------------------
def to_mermaid(comps, nets, hub):
    lines = ["graph LR"]
    # node declarations
    for ref, val in sorted(comps.items()):
        shape = (f'{ref}(["<b>{ref}</b><br/>{val}"])' if ref == hub
                 else f'{ref}["<b>{ref}</b><br/>{val}"]')
        lines.append(f"  {shape}")
    # edges grouped by bus
    seen_edges = set()
    for name, nodes in nets.items():
        bus = classify(name)
        refs = sorted({r for r, _ in nodes})
        if len(refs) < 2:
            continue
        # connect hub to each other ref if hub present, else chain
        others = [r for r in refs if r != hub]
        base = [hub] if hub in refs else [refs[0]]
        for o in others if hub in refs else refs[1:]:
            a = base[0]
            edge = tuple(sorted((a, o))) + (name,)
            if edge in seen_edges:
                continue
            seen_edges.add(edge)
            lines.append(f'  {a} -- "{name}" --> {o}')
    # styling
    for bus, color in BUS_COLOR.items():
        lines.append(f"  classDef {bus} fill:{color},stroke:#333,stroke-width:1px;")
    return "\n".join(lines)

# --- emit Graphviz DOT --------------------------------------------------------
def to_dot(comps, nets, hub):
    out = ['digraph ECU {', '  rankdir=LR; node [shape=box, style="rounded,filled", fillcolor="#f5f5f5"];']
    if hub:
        out.append(f'  "{hub}" [shape=doubleoctagon, fillcolor="#ffe6a7"];')
    for ref, val in sorted(comps.items()):
        out.append(f'  "{ref}" [label="{ref}\\n{val}"];')
    seen = set()
    for name, nodes in nets.items():
        refs = sorted({r for r, _ in nodes})
        if len(refs) < 2:
            continue
        anchor = hub if hub in refs else refs[0]
        for o in [r for r in refs if r != anchor]:
            key = tuple(sorted((anchor, o))) + (name,)
            if key in seen:
                continue
            seen.add(key)
            out.append(f'  "{anchor}" -> "{o}" [label="{name}", dir=none];')
    out.append('}')
    return "\n".join(out)

def main():
    if len(sys.argv) < 2:
        print(__doc__); sys.exit(1)
    path = Path(sys.argv[1])
    text = path.read_text(encoding="utf-8")
    comps, nets = parse(text)
    hub = find_hub(nets)
    print(f"Parsed {len(comps)} components, {len(nets)} nets. Hub = {hub}")

    mmd = path.with_suffix(".mmd")
    dot = path.with_suffix(".dot")
    mmd.write_text(to_mermaid(comps, nets, hub), encoding="utf-8")
    dot.write_text(to_dot(comps, nets, hub), encoding="utf-8")
    print(f"Wrote {mmd.name}  (Mermaid -> mermaid.live or VS Code preview)")
    print(f"Wrote {dot.name}  (Graphviz -> dot -Tsvg {dot.name} -o {dot.stem}.svg)")

if __name__ == "__main__":
    main()
