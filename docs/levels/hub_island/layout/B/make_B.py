import sys, math, json
sys.path.insert(0,'/workspace/rusty/island/layout')
import numpy as np
import make_layouts as L
from make_layouts import *
from PIL import Image, ImageDraw, ImageFont
opt=L.OPTIONS['B']
opt['pier_heading']=223.5
res=L.build(opt)
sh=opt['shift']
t={'deck':marker_pos(opt,'deck'),'fire':marker_pos(opt,'fire'),'vendor':marker_pos(opt,'vendor'),'soul':marker_pos(opt,'soul'),'memory':marker_pos(opt,'memory')}
st,routes=stats(res['wk'],t)
lj,li=np.where(res['land']); bx=(XS[li].min(),XS[li].max()); bz=(ZS[lj].min(),ZS[lj].max())
cur=current_stats()
bd=(-58.3,-24.0,-88.0,-59.7)
dxm=np.maximum(np.maximum(bd[0]-XS[li],XS[li]-bd[1]),0); dzm=np.maximum(np.maximum(bd[2]-ZS[lj],ZS[lj]-bd[3]),0)
gap=float(np.hypot(dxm,dzm).min())
out=dict(footprint=[bx[1]-bx[0],bz[1]-bz[0]],bbox_x=list(map(float,bx)),bbox_z=list(map(float,bz)),land=res['land_area'],walk=res['walk_area'],pier=res['pier_len'],pend=res['pend'],gap=gap,**{k:float(v) for k,v in st.items()},cur={k:(float(v) if v is not None else None) for k,v in cur.items()})
json.dump(out,open('B_numbers.json','w'),indent=1)
print(json.dumps(out,indent=1))
np.save('B_route.npy',np.array(routes['deck']))
import pickle; pickle.dump(dict(res={k:v for k,v in res.items() if k in('land','pier','plat','blocked','forced')},routes=routes),open('B_res.pkl','wb'))
