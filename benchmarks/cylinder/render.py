"""Create the four-page report and its standalone figures from saved runs."""
from pathlib import Path
import sys

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
from matplotlib.colors import Normalize
import numpy as np

from analyze import analyze, BASE, REPORT, MODES

navy,teal,red,grey = '#142F48','#008679','#C14828','#697988'
plt.rcParams.update({'font.size':10,'axes.spines.top':False,'axes.spines.right':False,
                     'text.color':navy,'axes.labelcolor':navy,'axes.edgecolor':'#adbeca',
                     'xtick.color':navy,'ytick.color':navy,'pdf.fonttype':42})


def page(n,title,sub):
    f = plt.figure(figsize=(12,8))
    f.text(.06,.94,'OPENFAST    /    BENCHMARK 02      •      FLOW PAST A CYLINDER',color=teal,weight='bold')
    f.text(.94,.94,f'CPU    /    {n} of 4',ha='right',color=grey)
    f.text(.06,.855,title,weight='bold',fontsize=22)
    f.text(.06,.804,sub,fontsize=11)
    return f


def finish(f,name,note):
    f.text(.06,.055,note,fontsize=10,linespacing=1.5)
    f.savefig(REPORT/'figures'/(name+'.png'),dpi=145)
    pdf.savefig(f)
    plt.close(f)


def column(rows,k):
    return np.array([r[k] for r in rows])


field,shadow,perf,drift,precision = analyze(Path(sys.argv[1]))
with PdfPages(BASE.parent/'benchmark_cylinder.pdf') as pdf:
    x,y = column(field,'x'),column(field,'y')
    f = page(1,'Potential flow around a circular tower',
             f'{len(x):,} probes in a 10 m/s stream   /   Tower radius 1 m   /   Colour shows velocity magnitude in m/s')
    # Use one colour scale across the three velocity fields and a separate
    # scale for the absolute vector difference from the doublet.
    for i,(m,label) in enumerate([('','Analytic'),('pin','Original'),('strict','Kokkos strict'),('error','Strict − analytic')]):
        ax = f.add_axes([.055+.233*i,.32,.195,.36])
        err = m=='error'
        u,v = (column(field,'strict'+k)-column(field,k) if err else column(field,m+k) for k in 'uv')
        values = np.full((33,33),np.nan)
        values[(4*y+16).astype(int),(4*x+16).astype(int)] = np.hypot(u,v)
        image = ax.imshow(values,origin='lower',extent=(-4.125,4.125,-4.125,4.125),
                          interpolation='nearest',cmap='magma' if err else 'viridis',
                          norm=Normalize(0,max(np.nanmax(values),1e-16) if err else 20))
        if not err:
            ix = (x%1==0)&(y%1==0)
            ax.quiver(x[ix],y[ix],u[ix],v[ix],color='white',scale=150,width=.006,pivot='middle')
        ax.add_patch(plt.Circle((0,0),1,facecolor='white',edgecolor=navy))
        ax.set(xticks=[-4,-2,0,2,4],yticks=[-4,-2,0,2,4],xlabel='x / R')
        if i==0:
            ax.set_ylabel('y / R')
        ax.set_title(label,weight='bold',pad=11)
        if i in (2,3):
            cb = f.add_axes([.055 if i==2 else .754,.205,.661 if i==2 else .195,.015])
            f.colorbar(image,cax=cb,orientation='horizontal')
    eu,ev = [r['max_abs'] for r in precision if r['reference']=='doublet' and r['mode']=='strict']
    finish(f,'field',f'Maximum strict error in m/s     axial {eu:.2e}     transverse {ev:.2e}.   The last panel shows the norm of the vector error.\n'
           'Each point samples a stationary blade node outside the cylinder. The analytic velocity includes the uniform inflow.')

    f = page(2,'Tower shadow at 47% blade radius',
             'Downwind rotor at zero yaw   /   Chord-normal force coefficient averaged over the last three turns')
    for i,speed in enumerate((7,17)):
        ax = f.add_axes([.08+i*.47,.365,.39,.325])
        dx = f.add_axes([.08+i*.47,.19,.39,.11])
        for j,(model,name,color) in enumerate([('control','Off',grey),('powles','Powles',teal),('eames','Eames',navy)]):
            rows = [r for r in shadow if r['case']==model+str(speed)]
            a = column(rows,'azimuth')
            if j==0:
                ax.plot(a,column(rows,'measured'),color=red,lw=2.3,label='Tunnel',zorder=4)
            ax.plot(a,column(rows,'pin'),color=color,ls='--' if j==0 else '-',label=name,lw=1.8)
            ax.plot(a[::7],column(rows,'strict')[::7],ls='',marker='o',ms=4,mfc='white',mec=color)
            dx.plot(a,column(rows,'strict')-column(rows,'pin'),color=color)
        ax.set_title(f'{speed} m/s',weight='bold',loc='left')
        ax.set_ylabel('Normal force coefficient')
        ax.tick_params(labelbottom=False)
        dx.set(xlabel='Blade azimuth (deg)',ylabel='Strict − pin',yticks=[0])
        for chart in (ax,dx):
            chart.set(xticks=[130,155,180,205,230],xlim=(130,230))
            chart.grid(color='#e2e9ed',lw=.7)
        if i==1:
            ax.legend(ncol=4,loc='lower right',bbox_to_anchor=(1.03,1),frameon=False,columnspacing=.9)
    finish(f,'shadow','Lines show the original solver. Open circles mark the strict port. Tunnel traces come from Simms et al. (2001), Figs. 30–31.\n'
           'Both models predict a late, shallow minimum at 7 m/s and a deeper minimum than measured at 17 m/s. No phase shift was fitted.')

    f = page(3,'How well do the models capture the dip?',
             'Normal force coefficient at 0.47R   /   101 azimuth samples from 130° to 230°   /   Zero yaw')
    speeds = [7,17]
    models = ['control','powles','eames']
    labels = ['Shadow off','Powles','Eames']
    colors = [grey,teal,navy]
    for i,speed in enumerate(speeds):
        left = .07+.47*i
        ax = f.add_axes([left+.10,.49,.27,.19])
        f.text(left,.72,f'{speed} m/s',fontsize=14,weight='bold')
        rms = [next(r['rmse'] for r in precision if r['case']==m+str(speed)
                    and r['mode']=='pin' and r['reference']=='tunnel') for m in models]
        ax.barh([2,1,0],rms,height=.54,color=colors)
        ax.set(yticks=[2,1,0],yticklabels=labels,xlim=(0,.26),xticks=[0,.1,.2])
        ax.set_xlabel('RMSE against tunnel data',fontsize=9)
        for j,v in enumerate(rms):
            ax.text(v+.004,2-j,f'{v:.4f}',va='center',fontsize=9)
        for off,title in zip([0,.14,.245],['Curve','Minimum','Azimuth']):
            f.text(left+off,.362,title,color=grey,fontsize=10)
        f.add_artist(plt.Line2D([left,left+.37],[.345,.345],color='#cbd8de',lw=1))
        for j,(label,model,key,color) in enumerate([('Tunnel','powles','measured',red),
                                                    ('Powles','powles','pin',teal),
                                                    ('Eames','eames','pin',navy)]):
            row = min((r for r in shadow if r['case']==model+str(speed)),key=lambda r:r[key])
            y = .306-.048*j
            f.text(left,y,label,color=color,weight='bold')
            f.text(left+.14,y,f'{row[key]:.3f}')
            f.text(left+.245,y,f"{row['azimuth']:.0f}°")
    f.text(.07,.138,'At 17 m/s the flat control has the lowest window RMSE, although it misses the dip.',weight='bold',fontsize=11)
    finish(f,'tunnel-errors','The rigid simulation fixes rotor speed at 72 rpm and tip pitch at 3°. Tower drag coefficient 1.0 and turbulence intensity 0.10 are assumed.\n'
           'Tunnel values are digitized from NREL/TP-500-29494, Figs. 30–31. The flat control has no distinct minimum. All three builds agree.')

    f = page(4,'CPU cost and agreement over time',
             'Intel Core Ultra 7 255H   /   One thread   /   Double precision   /   One process per case and configuration')
    ax = f.add_axes([.095,.43,.48,.28])
    dx = f.add_axes([.68,.43,.255,.28])
    cases = [r['case'] for r in perf if 'field' not in r['case'] and r['mode']=='pin']
    for j,(m,label,col) in enumerate(zip(MODES,['Original','Strict','Fast'],[navy,teal,'#E39747'])):
        wall = [r['wall_s'] for r in perf if r['case'] in cases and r['mode']==m]
        ax.bar(np.arange(6)+(j-1)*.25,wall,width=.23,label=label,color=col)
        if j:
            lines = [r for r in drift if r['mode']==m and r['case'] in cases]
            dx.plot(lines[0]['t'],np.max([r['err'] for r in lines],axis=0),color=col,lw=3 if j==1 else 1.6,ls='-' if j==1 else '--')
    ax.set(xticks=np.arange(6),xticklabels=[n+'\n'+s+' m/s' for s in ['7','17'] for n in ['Off','Powles','Eames']],
           ylabel='Elapsed time (s)')
    ax.legend(ncol=3,loc='lower left',bbox_to_anchor=(0,1),frameon=False)
    dx.set(xlabel='Simulation time (s)',ylabel='Max. normalized difference',xlim=(0,5),yticks=[0])
    dx.set_title('Port vs original',loc='left',weight='bold')
    for j,m in enumerate(MODES):
        rows = [r for r in perf if r['mode']==m]
        wall = sum(r['wall_s'] for r in rows if r['case'] in cases)
        sweep = sum(r['wall_s'] for r in rows if r['case'] not in cases)
        f.text(.09,.275-.046*j,m.upper(),color=teal,weight='bold')
        f.text(.21,.275-.046*j,f'33 field slices    {sweep:.2f} s          6 rotor runs    {wall:.2f} s          Mean per rotor step    {1000*wall/15000:.3f} ms')
    import csv
    with (BASE/'staged/active.csv').open() as stream:
        active = list(csv.DictReader(stream))
    for mode in MODES[1:]:
        rows = [r for r in active if r['mode']==mode]
        if len(rows)!=37 or any(r['calls']!=r['dispatched'] or r['channels']!=r['identical']
                                or r['backend']!='OpenMP' for r in rows):
            raise ValueError('Review the staged CPU evidence')
        calls = sum(int(r['calls']) for r in rows)
        channels = sum(int(r['channels']) for r in rows)
        if mode=='strict':
            counts = calls,channels
        elif counts!=(calls,channels):
            raise ValueError('Different path coverage across modes')
    f.text(.09,.128,f'Separate OpenMP check per mode     {calls:,} Kokkos tower calls    /    {channels:,} matching channels    /    CPU only',
           weight='bold',color=teal,fontsize=10)
    finish(f,'cost','Wall time includes startup and text output. Single observations do not establish a speedup. Timings use default host dispatch.\n'
           'The drift plot takes the largest absolute difference divided by each nonzero channel peak across all six rotor cases.')
