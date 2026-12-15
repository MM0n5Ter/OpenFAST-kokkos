# ww.dump (ofk_ww_dump) per AD_UpdateStates call: [Inflow(1) wake: 3X][Inflow(2) wake: 3X][V_wind(1): 3X][V_wind(2): 3(LL+P)],
# X = iWake_end + P (P = points after the grids). Per-call size F from the number of calls; X: Inflow(1) == V_wind(1) on most
# floats (the tower changes some). Checks that every differing float lies in the Inflow(2) chunk and none in V_wind(2).
import sys, numpy as np
sys.path.insert(0, sys.argv[4]); import fast_io
a=np.fromfile(sys.argv[1],dtype='<f8'); b=np.fromfile(sys.argv[2],dtype='<f8')
rows=fast_io.load_output(sys.argv[3])[0].shape[0]
for n in (rows-1, rows, 2*(rows-1), 2*rows, 3*(rows-1)):
    if a.size % n or (a.size//n) % 3: continue
    F=a.size//n; best=(0,0)
    for X in range(F//9, max(0, F//9-3000), -1):
        if (F-9*X) % 3: continue
        e=int(np.sum(a[:3*X].view('<u8')==a[6*X:9*X].view('<u8')))
        if e>best[1]: best=(X,e)
    X,e=best
    if X and e/(3*X) > 0.9: break
else:
    print("layout not found"); sys.exit(1)
d=np.nonzero(a.view('<u8')!=b.view('<u8'))[0]; r=d%F
print(f"calls {n} (outb rows {rows}), F {F}, X {X} (Inflow1==Vwind1 on {e/(3*X):.3f}), LL+P {(F-9*X)//3}; {d.size} differing floats, "
      f"rel [{r.min()},{r.max()}]; all in Inflow(2) chunk [{3*X},{6*X}): {bool(np.all((r>=3*X)&(r<6*X)))}; none in V_wind(2): {not np.any(r>=9*X)}")
