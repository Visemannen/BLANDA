"""Run from the directory containing SelectionSurvey output."""
from pathlib import Path
import math,csv,statistics as st
names=['Bass','Lead Classic','Lead FM','Lead Wave','Stab','Pluck','Pad','Keys','Strings','Texture','Wild']
def distance(x,y):
    return math.dist(x[6:16],y[6:16])+.35*math.dist(x[16:22],y[16:22])+.50*abs(x[5]-y[5])
def evaluate(f):
    data=[list(map(float,row)) for row in csv.reader(open(f'features{f}.csv'))]
    rows={int(x[1]):x for x in data}
    ref=st.median(x[3] for x in data[:80])
    safe={i:abs(x[3]-ref)<=6 and x[4]<.95 and x[5]**2 < .75 for i,x in rows.items()}
    distances={(i,j):distance(x,y) for i,x in rows.items() for j,y in rows.items()}
    threshold=sorted(distances[x[1],y[1]] for i,x in enumerate(data[:80]) for y in data[:i])[316]
    trials=[list(map(int,row)) for row in csv.reader(open(f'trials{f}.csv'))]
    results=[]
    for group in zip(*trials):
        near=outside=0
        for a,b,c in zip(group[::3],group[1::3],group[2::3]):
            near+=min(distances[a,b],distances[a,c],distances[b,c])<=threshold
            outside+=not all(safe[i] for i in [a,b,c])
        results.extend([near/10,outside/10])
    return results+[ref,min(x[3] for x in data),max(x[4] for x in data)]
rows=[evaluate(i) for i in range(11)]
with open('selection.csv','w',newline='') as fp:
    writer=csv.writer(fp)
    writer.writerow(['family','randomNear%','randomOutside%','selectedNear%','selectedOutside%','coldNear%','coldOutside%','medianDB','minDB','peak'])
    for name,row in zip(names+['Mean'],rows+[list(map(st.mean,zip(*rows)))]):
        writer.writerow([name]+[round(x,4) for x in row])
        print(name, *(round(x,2) for x in row))
