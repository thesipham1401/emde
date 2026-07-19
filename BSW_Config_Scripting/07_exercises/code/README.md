# Scripting Code

Eight runnable Python programs plus a reusable library and a test suite. Standard library only — **no installs, no AUTOSAR tool license**. Everything operates on the sample configs in `data/`.

## Run it
```bash
python3 test_all.py      # 43 checks across the library and every script - start here
python3 01_query.py      # read & query a configuration
python3 02_report.py     # generate CSV + Markdown reports  -> out/
python3 03_diff.py       # semantic diff of the two sample configs
python3 04_modify.py     # safe bulk edits            -> out/modified_ecu.arxml
python3 05_generate.py   # generate config from signals.csv -> out/generated_ecu.arxml
python3 06_codegen.py    # generate Com_Cfg.c/.h      -> out/
python3 07_validate.py   # lint a config (defaults to the defective variant)
```
Each script takes optional path arguments, e.g. `python3 07_validate.py data/sample_ecu.arxml`.

## Files
| File | What it teaches |
|------|-----------------|
| `arxml.py` | The reusable helper library — load, navigate, read/write params & refs, index, flatten. Everything imports this. |
| `01_query.py` | Reading & navigating: module → containers → params → references. |
| `02_report.py` | Turning a config into CSV + Markdown reports. |
| `03_diff.py` | Semantic diff — comparing meaning, not text. |
| `04_modify.py` | Safe editing: bulk changes, structural fixes, guarded additions. |
| `05_generate.py` | Generating config from a `signals.csv` spec, with spec validation. |
| `06_codegen.py` | Generating C (`Com_Cfg.c/.h`) from config — a mini BSW generator. |
| `07_validate.py` | A configuration linter — the CI gate. |
| `test_all.py` | Regression tests for the library and all scripts (43 checks). |
| `data/sample_ecu.arxml` | A small, valid, realistic EcuC config (Com, CanIf, Os). |
| `data/sample_ecu_variant.arxml` | The same ECU one release later: 3 real changes + 3 planted defects. |
| `data/signals.csv` | The spec that drives `05_generate.py`. |

## The pipeline these form
```
signals.csv --05_generate--> config.arxml --07_validate--> (gate) --06_codegen--> Com_Cfg.c/.h --> compile
                                  ^                                     |
                                  +------------ 01/02/03/04 read, report, diff, edit
```

## Compiling the generated C (optional)
```bash
python3 06_codegen.py
mkdir -p /tmp/cfg && cp out/Com_Cfg.* /tmp/cfg/
cat > /tmp/cfg/Std_Types.h <<'EOF'
typedef unsigned char uint8; typedef signed char sint8;
typedef unsigned short uint16; typedef signed short sint16;
typedef unsigned int uint32; typedef signed int sint32; typedef unsigned char boolean;
EOF
cat > /tmp/cfg/main.c <<'EOF'
#include "Com_Cfg.h"
#include <stdio.h>
int main(void){ printf("%u signals\n", COM_NUM_SIGNALS);
  printf("VehicleSpeed pos=%u size=%u\n",
    Com_SignalConfig[COM_SIGNAL_VEHICLESPEED].bitPosition,
    Com_SignalConfig[COM_SIGNAL_VEHICLESPEED].bitSize); return 0; }
EOF
cd /tmp/cfg && gcc -std=c99 -Wall -Wextra -I. main.c Com_Cfg.c -o t && ./t
```
Verified to compile clean and run.

## How to get the most from these
1. **Run `test_all.py` first** so you know the baseline is green.
2. **Read `arxml.py` before the scripts** — the scripts are thin; the library is the vocabulary.
3. **Do the exercises** (`../exercises.md`) — most are "modify this script," which is how the skill actually forms.
4. **Break things**: plant a defect in a config and watch `07_validate.py` catch it; change a value and watch `03_diff.py` report exactly it.
5. **Keep the suite green** as you extend — that's the CI discipline the workspace teaches, applied to your own learning.

## A note on the sample data
`sample_ecu.arxml` is deliberately small enough to read top to bottom, but structured exactly like real tool output (module → container → parameters → references, with nested sub-containers). The `_variant` file's planted defects — a dangling reference, a duplicate short-name, an out-of-range bit size — are the three most common real-world configuration errors, which is why the validator targets them.
