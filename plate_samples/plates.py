"""What a Vietnamese plate can look like, and repairing small reading mistakes."""
import re
from collections import defaultdict

_VALID = re.compile(r"\d{2}[A-Z][A-Z0-9]?\d{4,5}")
_TO_DIGIT = str.maketrans("OQDILZASGTB", "00011245678")
_TO_LETTER = str.maketrans("082456", "DBZASG")


def normalise(text):
    return re.sub(r"[^0-9A-Z]", "", (text or "").upper())


def is_valid(text):
    return bool(_VALID.fullmatch(text))


def fix(text):
    """Digits read as letters and the other way round, put right by their place on the plate.

    Only when that gives a possible plate; anything else is left as it was read.
    """
    text = normalise(text)
    if is_valid(text) or not 7 <= len(text) <= 9:
        return text
    tail = 4 if len(text) == 7 else 5
    head = text[:-tail]
    tried = (head[:2].translate(_TO_DIGIT) + head[2].translate(_TO_LETTER) + head[3:]
             + text[-tail:].translate(_TO_DIGIT))
    return tried if is_valid(tried) else text


def pretty(text):
    if not is_valid(text):
        return text
    tail = 4 if len(text) == 7 else 5
    head, number = text[:-tail], text[-tail:]
    return f"{head}-{number}" if tail == 4 else f"{head}-{number[:3]}.{number[3:]}"


def vote(reads):
    """One (plate, confidence) out of the readings of several pictures of the same truck."""
    reads = [(t, c) for t, c in reads if t]
    possible = [r for r in reads if is_valid(r[0])] or reads
    if not possible:
        return "", 0.0
    weight = defaultdict(float)
    for text, sure in possible:
        weight[text] += sure
    best = max(weight, key=weight.get)
    own = [c for t, c in possible if t == best]
    return best, sum(own) / len(own) * len(own) / len(possible)
