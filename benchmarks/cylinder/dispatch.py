"""Check the execution space and the tower dispatch counters together."""
import re


def active(meta):
    return meta.get('model') != 'control'


def counters(log, mode, backend):
    banner = re.findall(r'\[ofk_twr\] tower-influence: mode=(\w+).*?device path from 1 points \((\w+)\)',log)
    if banner != [(mode, backend)]:
        raise ValueError(f'Expected {mode} on {backend}, saw {banner}')
    counts = [(int(c),int(d)) for c,d in re.findall(
        r'\[ofk_twr\] (?:free|evicted|finalize) key=.*? r8: .*?calls=(\d+) device=(\d+)', log)]
    if not counts or any(c <= 0 or c != d for c,d in counts):
        raise ValueError(f'Incomplete tower dispatch counters {counts}')
    return sum(c for c,_ in counts)
