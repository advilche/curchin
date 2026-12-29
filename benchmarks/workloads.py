"""Deterministic benchmark programs that use only the current grammar.

Each builder returns (expression, value, stats). Values are tracked while the
text is built, so that no workload divides by zero or overflows an int.
"""
import random

SEED = 3744
LIMIT = 1_000_000


def _term(rng):
    """A literal, or a short * / chain. Returns (text, value, operands)."""
    a = rng.randint(1, 99)
    kind = rng.randrange(4)
    if kind == 0:
        b = rng.randint(2, 9)
        return f"{a} * {b}", a * b, 2
    if kind == 1:
        b = rng.randint(2, 9)
        return f"{a} / {b}", a // b, 2
    return str(a), a, 1


def _join(rng, value, term_value):
    """Picks + or - so the running value stays small."""
    if value + term_value > LIMIT:
        return "-", value - term_value
    if value - term_value < -LIMIT:
        return "+", value + term_value
    if rng.randrange(2):
        return "+", value + term_value
    return "-", value - term_value


def flat(rng, terms):
    text, value, operands = _term(rng)
    parts = [text]
    for _ in range(terms - 1):
        t, v, n = _term(rng)
        op, value = _join(rng, value, v)
        parts += [op, t]
        operands += n
    return " ".join(parts), value, {"operands": operands, "paren_depth": 0}


def nested(rng, groups, depth):
    """`groups` right-nested parenthesised chains, added together."""

    def group(level):
        a = rng.randint(1, 99)
        if level == 0:
            return str(a), a, 1
        inner, v, n = group(level - 1)
        if rng.randrange(2):
            op, value = _join(rng, a, v)
            return f"({a} {op} {inner})", value, n + 1
        op, value = _join(rng, v, a)
        return f"({inner} {op} {a})", value, n + 1

    text, value, operands = group(depth)
    parts = [text]
    for _ in range(groups - 1):
        t, v, n = group(depth)
        op, value = _join(rng, value, v)
        parts += [op, t]
        operands += n
    return " ".join(parts), value, {"operands": operands, "paren_depth": depth}


def build(smoke=False, stress=False):
    specs = [
        ("flat_small", flat, (10,)),
        ("flat_medium", flat, (1000,)),
        ("flat_large", flat, (20000,)),
        ("nested_small", nested, (4, 4)),
        ("nested_medium", nested, (64, 16)),
        ("nested_large", nested, (600, 32)),
    ]
    if smoke:
        specs = [specs[0], specs[3]]
    if stress:
        specs.append(("stress_flat_60000", flat, (60000,)))

    result = []
    for name, builder, args in specs:
        rng = random.Random(f"{SEED}-{name}")
        expression, value, stats = builder(rng, *args)
        source = f"int main(void) {{\n  return {expression};\n}}\n"
        result.append({"name": name, "source": source, "value": value,
                       "exit_status": value & 0xFF, **stats})
    return result
