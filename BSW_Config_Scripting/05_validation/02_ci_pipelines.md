# Validation 02 — Configuration in CI

Companion scripts: `07_validate.py`, `test_all.py`.

## 1. Configuration is source — treat it like source
ARXML configuration belongs in version control alongside the code, and every change to it should go through the same gates code does: review, automated checks, a merge that can be blocked. The moment configuration lives only inside a tool's workspace on one engineer's machine, you lose history, review, and reproducibility. Committing the ARXML (and the generated reports) is the foundation everything below rests on.

## 2. What runs on every push
A configuration CI pipeline, from cheapest/fastest to most expensive:

```
1. Well-formedness      - does every ARXML parse?              (seconds)
2. Schema validation    - does it conform to the AUTOSAR XSD?  (seconds, needs lxml + xsd)
3. Custom linting       - 07_validate.py project rules         (seconds)
4. Semantic diff        - 03_diff.py vs the base branch        (seconds)
5. Script self-tests    - test_all.py                          (seconds)
6. Tool generation      - vendor CLI: validate + generate C    (minutes, needs a license)
7. Compile              - does the generated BSW build?        (minutes)
```
Order matters: run the fast, license-free Python checks first so the common mistakes fail in seconds, and only spend the slow licensed tool step on changes that already passed the cheap gates.

## 3. Exit codes are the contract
Every script here returns a meaningful exit status, which is the entire interface between a script and a pipeline:
```bash
python3 07_validate.py config.arxml   || exit 1   # errors -> fail the job
python3 03_diff.py base.arxml new.arxml            # non-zero if changed (gate frozen modules)
python3 test_all.py                    || exit 1   # a broken script fails the build
```
A script that always exits 0 is useless in CI. Design every automation with "how does the pipeline know it failed?" in mind — that's why each script in this workspace ends in `sys.exit(main())` returning 0/1.

## 4. A minimal pipeline (GitHub Actions shape)
```yaml
name: ecu-config
on: [pull_request]
jobs:
  validate:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-python@v5
        with: { python-version: "3.x" }
      - name: Self-tests
        run: cd scripts && python3 test_all.py
      - name: Lint every config
        run: |
          for f in config/*.arxml; do
            python3 scripts/07_validate.py "$f" || exit 1
          done
      - name: Semantic diff vs base
        run: python3 scripts/03_diff.py base_config.arxml config/ecu.arxml || true
      - name: Regenerate report (must be up to date)
        run: |
          python3 scripts/02_report.py config/ecu.arxml
          git diff --exit-code out/config_report.md   # fails if the committed report is stale
```
The report-freshness check is a neat trick: it forces the committed, human-readable report to match the actual config, so reviewers can trust it.

## 5. Pre-commit gates
Catch the cheapest errors before they even reach CI, with a pre-commit hook:
```bash
#!/bin/sh
# .git/hooks/pre-commit
for f in $(git diff --cached --name-only --diff-filter=ACM | grep '\.arxml$'); do
    python3 scripts/07_validate.py "$f" || {
        echo "Config validation failed for $f - commit blocked."; exit 1; }
done
```
Same script, earlier gate. Fast checks belong as close to the engineer as possible.

## 6. What "green" should mean
A merge to the config is safe to accept when:
1. every ARXML parses and is schema-valid,
2. `07_validate.py` reports zero errors,
3. the semantic diff shows only intended changes (frozen modules untouched),
4. `test_all.py` passes (the scripts themselves still work),
5. the vendor tool generates without error and the result compiles.

Encode that as required checks and configuration stops being a source of "how did *that* ship?" surprises. The whole workspace exists to make each of those five lines an automated, repeatable command.

## 7. The scripts are software too
`test_all.py` isn't decoration. Your config scripts edit safety-relevant data; a regression in them can silently corrupt a configuration. Testing them — with fixtures like the valid/variant sample pair — is the same discipline you'd apply to any code in the build. A script you trust in CI is a script you've tested.

## Self-check
1. Why should ARXML configuration live in version control, and be reviewed like code?
2. List the CI stages in order and explain why that order.
3. Why are exit codes "the contract," and what's wrong with a script that always exits 0?
4. What does the report-freshness check guarantee?
5. What five conditions should hold before a config change is merged?
6. Why test the scripts themselves?
