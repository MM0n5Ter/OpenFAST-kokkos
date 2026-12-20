"""Generate GNU stream fixtures and independently predict the nodal outputs."""
from itertools import product
from random import Random
from struct import pack

PREFIX = "BldNdOuts_SetOutParam:"
PARENT = "AllBldNdOuts_SetParameters:"
NEGATIVE = "Negative channels not allowed for nodal outputs. Resetting channel name."


def fixed(text, size=20):
    return text[:size].ljust(size).encode("ascii")


def ints(*values):
    return pack("=" + "i"*len(values), *values)


def cases(table, stride):
    mixed = ["MM", "mM", "MAlpha", "-Alpha", "_Alpha", "FBN", "-FBXA", "BAD", "-BAD", "Cl"]
    if stride:
        yield "N09_stride", mixed, {}
        yield "N09_table", list(table), {"mhk": 1, "wake": 3}
        return
    yield "N02_sign", mixed[:5], {}
    yield "N03_disabled", mixed[5:7], {}
    for length in (8196, 1, 36, 121):
        yield f"N04_mixed_{length}", mixed, {"width": length}
    yield "N01_alias", ["cM", "CmA", "CXA", "Cn", "UiN", "VINDXP", "cM"], {}
    for wake, mhk, ua in product((0, 1, 3), range(2), range(2)):
        yield f"N05_{wake}_{mhk}_{ua}", list(table), dict(wake=wake, mhk=mhk, ua=ua)
    for blades in (-1, 0, 3):
        yield f"N06_blades_{blades}", ["ALPHA"], {"blades": blades}
    yield "N06_empty", [], {}
    yield "N06_clamp_empty", [], {"blades": 3}
    for i, nodes in enumerate(("tip", "Root", '"4,2,4"', "3 1", "0", "6", "", "bad")):
        yield f"N07_{i}", ["alpha"], {"nodes": nodes}
    yield "N08_preallocated", ["ALPHA"], {"probe": 1}
    yield "N08_nodes", ["ALPHA"], {"probe": 2}
    yield "N09_width", ["", " ALPHA", "-", "M", "ALPHA".ljust(19)+"x", "-ALPHA".ljust(19)+"x",
                         "A"*19, "B"*20, "_MM", "mMISSING", "ALPHA"], {}
    yield "N10_headers", ["VUndxi", "FBN"], {"nodes": '"4,2,4"', "probe": 3}
    for seed in (1, 7):
        rng = Random(seed)
        for i in range(200):
            requests = [rng.choice(("", "-", "_", "M", "m")) + rng.choice([*table, "BAD"]).lower()
                        for _ in range(rng.randint(1, 20))]
            yield f"random_{seed}_{i}", requests, dict(wake=rng.choice((0, 1, 3)), ua=rng.randrange(2),
                mhk=rng.randrange(2), nodes=rng.choice(("ALL", "tip", "Root", "3 1")))


def predict(table, requests, stride, wake=1, mhk=0, ua=0, width=8196, blades=2, nodes="ALL", probe=0):
    count = len(requests)
    raw = (ints(count, blades, wake, mhk, ua, width, probe) + fixed(nodes, 1024)
           + b"".join(map(fixed, requests + ["-TAIL", "TAIL"])))
    nb = min(2, max(0, blades))
    selected = {"ALL": [1,2,3,4,5], "tip": [5], "Root": [1], '"4,2,4"': [4,2,4],
                "3 1": [3,1], "0": [0], "6": [6], "": [], "bad": []}[nodes] if nb else []
    status, message, records = 0, "", []
    if stride:
        nb, selected = 0, []
    if probe == 2:
        selected = []
        status, message = 4, PARENT+"Error allocating memory for the AeroDyn BldNd_BlOutNd array."
    elif nodes in ("0", "6", "", "bad"):
        status = 4
        message = PARENT + {"0": "Invalid node listed in BldNd_BlOutNd. Nodes must be in the range [1,5].",
                            "6": "Invalid node listed in BldNd_BlOutNd. Nodes must be in the range [1,5].",
                            "": "Error reading nodes from BldNd_BlOutNd.",
                            "bad": "Error reading numeric nodes from BldNd_BlOutNd."}[nodes]
    if status or (not nb and not stride):
        count = 0
    total = nb * len(selected) * count
    if blades > 2 and not total:
        status = 2
        message = PARENT+" Number of blades to output data at all blade nodes (BldNd_BladesOut) must be no more than the total number of blades, 2."
    if probe == 1:
        records = [("keep",777,"units",-1)]*2
        status, message = 4, PREFIX+"Error allocating memory for the AeroDyn BldNd_OutParam array."
    elif total or stride:
        for request in requests:
            name = request
            key = name.upper()[:19].rstrip(" ")
            if name.startswith(("-", "_")) or (key.startswith("M") and key not in table):
                name = name[1:]
                key = name.upper()[:19].rstrip(" ")
                message = (message.rstrip(" ") + ("\n" if status else "") + PREFIX + NEGATIVE)[:width]
                status = max(3, status)
            index, units = table.get(key, (0, "INVALID"))
            if not index:
                message = (message.rstrip(" ") + ("\n" if status else "") + PREFIX
                           + name.rstrip(" ") + " is not an available output channel.")[:width]
                status = 4
            if ((not mhk and 133 <= index <= 156) or (wake != 3 and 130 <= index <= 132)
                    or (wake == 3 and index in (73,74,109,110)) or (wake != 1 and 123 <= index <= 129)
                    or ((not ua or wake == 3) and 112 <= index <= 116)):
                index, units = 0, "INVALID"
            records.append((name,index,units,int(index != 0)))
    expected = (ints(status) + fixed(message,width) + ints(nb,count,len(selected),total,*selected,len(records))
                + b"".join(fixed(name)+ints(idx)+fixed(unit)+ints(sign) for name,idx,unit,sign in records))
    return raw, expected
