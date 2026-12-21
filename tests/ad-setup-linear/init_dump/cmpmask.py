#!/usr/bin/env python3
"""cmpmask.py <pin1> <pin2> <ov>: print '<differ> <masked>' = bytes where ov != pin1 outside the mask,
and the mask size (bytes where the two pin runs differ: uninitialised storage the pin itself does not
reproduce). Sizes must match; a size mismatch prints 'size'."""
import sys
a, b, c = (open(f, 'rb').read() for f in sys.argv[1:4])
if not (len(a) == len(b) == len(c)):
    print('size', len(a), len(b), len(c)); sys.exit()
mask = [i for i in range(len(a)) if a[i] != b[i]] if a != b else []
ms = set(mask)
d = 0 if a == c else sum(1 for i in range(len(a)) if a[i] != c[i] and i not in ms)
print(d, len(mask))
