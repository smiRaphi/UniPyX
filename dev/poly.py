def reverse_bits(value: int, width: int) -> int:
    """Reverse the lowest `width` bits of an integer."""
    if width < 0:
        raise ValueError("width must be non-negative")
    mask = (1 << width) - 1
    value &= mask
    result = 0
    for _ in range(width):
        result = (result << 1) | (value & 1)
        value >>= 1
    return result


def normal_to_reversed(poly: int, width: int) -> int:
    """Convert a normal (MSB-first, width-bit) polynomial to reversed (LSB-first)."""
    return reverse_bits(poly, width)


def reversed_to_normal(poly: int, width: int) -> int:
    """Convert a reversed (LSB-first, width-bit) polynomial to normal (MSB-first)."""
    return reverse_bits(poly, width)


def normal_to_full(poly: int, width: int) -> int:
    """Convert a width-bit normal polynomial to full (width + 1)-bit form with x^width set."""
    mask = (1 << width) - 1
    return (1 << width) | (poly & mask)


def full_to_normal(full_poly: int, width: int) -> int:
    """Convert a full (width + 1)-bit polynomial to width-bit normal form (drops x^width)."""
    mask = (1 << width) - 1
    return full_poly & mask


def normal_to_reciprocal(poly: int, width: int) -> int:
    """
    Convert a width-bit normal polynomial to its width-bit reciprocal normal form.

    For P(x) = x^W + sum_{i=0}^{W-1} c_i x^i, the reciprocal polynomial is
    R(x) = x^W * P(1/x) = 1 + sum_{i=0}^{W-1} c_i x^{W-i}.
    Returns R(x) without its x^W term, in width-bit normal representation.
    """
    mask = (1 << width) - 1
    rev = reverse_bits(poly, width)
    return ((rev << 1) | 1) & mask


def reciprocal_to_normal(recip_poly: int, width: int) -> int:
    """Convert a width-bit reciprocal normal polynomial back to width-bit normal form."""
    return normal_to_reciprocal(recip_poly, width)


def normal_to_koopman(poly: int, width: int) -> int:
    """
    Convert a width-bit normal polynomial to Koopman notation.

    Koopman notation shifts the (width + 1)-bit polynomial right by 1 so that
    bit (width - 1) is x^width and bit 0 is x^1 (x^0 is implicit).
    """
    full = normal_to_full(poly, width)
    return full >> 1


def koopman_to_normal(koopman_poly: int, width: int) -> int:
    """Convert a Koopman-notation polynomial back to width-bit normal form."""
    mask = (1 << width) - 1
    full = (koopman_poly << 1) | 1
    return full & mask


def normal_to_algebraic(poly: int, width: int, var: str = "x") -> str:
    """Format a width-bit normal CRC polynomial as a human-readable GF(2) expression."""
    full = normal_to_full(poly, width)
    terms: list[str] = []
    for deg in range(width, -1, -1):
        if (full >> deg) & 1:
            if deg == 0:
                terms.append("1")
            elif deg == 1:
                terms.append(var)
            else:
                terms.append(f"{var}^{deg}")
    return " + ".join(terms) if terms else "0"

import re
def algebraic_to_normal(expr: str, width: int, var: str = "x") -> int:
    """
    Parse a GF(2) algebraic polynomial string into a width-bit normal integer.

    Supports terms like `x^32`, `x^26`, `x`, `1`, and `0` separated by `+` or `-`
    (since addition and subtraction are identical over GF(2)).
    """
    if width < 0:
        raise ValueError("width must be non-negative")

    cleaned = expr.strip().replace('**','^')
    if not cleaned or cleaned == "0":
        return 0

    escaped_var = re.escape(var)
    token_pattern = re.compile(rf"^{escaped_var}(?:\^(\d+))?$")

    full_poly = 0
    for raw_term in re.split(r"[+-]", cleaned):
        term = raw_term.strip()
        if not term or term == "0":
            continue
        if term == "1":
            deg = 0
        else:
            match = token_pattern.fullmatch(term)
            if not match:
                raise ValueError(f"Unsupported polynomial term: {term!r}")
            deg = 1 if match.group(1) is None else int(match.group(1))

        if deg > width:
            raise ValueError(f"Term degree {deg} exceeds polynomial width {width}")

        # Toggle bit in GF(2) in case a term appears more than once
        full_poly ^= 1 << deg

    mask = (1 << width) - 1
    return full_poly & mask

def conv(i:str):
    if ':' in i: fmt,i = i.split(':',1)
    elif i.startswith(('x^','x**')): fmt = 'a'
    assert fmt in 'aknr'

    if '|' in i:
        i,w = i.rsplit('|',1)
        w = int(w,base=0)
    else:
        i = int(i,base=0)
        w = ((i.bit_length() + 7) // 8) * 8

    if fmt == 'a':
        v = algebraic_to_normal(i,w)
    else:
        if isinstance(i,str): i = int(i,base=0)
        if fmt == 'k': v = koopman_to_normal(i,w)
        elif fmt == 'n': v = i
        elif fmt == 'r': v = reciprocal_to_normal(i,w)

    return v,w

if __name__ == '__main__':
    from sys import argv

    if len(argv) > 1: i = argv[1]
    else: i = input(': ')
    v,w = conv(i)
    print(f'0x{v:0{(w+3)//4}X}')
