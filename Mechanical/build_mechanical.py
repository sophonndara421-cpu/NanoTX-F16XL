#!/usr/bin/env python3
"""Local-only mesh assembly. Requires numpy and matplotlib; no network or CAD downloads."""
from pathlib import Path
import numpy as np, re, struct, json, shutil, hashlib
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
ROOT=Path(__file__).resolve().parents[1]; OUT=Path(__file__).resolve().parent
DT=np.dtype([('n','<f4',(3,)),('v','<f4',(3,3)),('a','<u2')])
def load(p):
 b=Path(p).read_bytes()
 if len(b)>=84 and len(b)==84+50*struct.unpack_from('<I',b,80)[0]: return np.frombuffer(b,dtype=DT,offset=84)['v'].astype(float)
 return np.array(re.findall(rb'vertex\s+([+\-\d.eE]+)\s+([+\-\d.eE]+)\s+([+\-\d.eE]+)',b),float).reshape(-1,3,3)
def save_stl(p,t):
 n=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]); norm=np.linalg.norm(n,axis=1); n/=np.maximum(norm[:,None],1e-20)
 a=np.zeros(len(t),dtype=DT);a['n']=n;a['v']=t
 Path(p).write_bytes(b'NanoTX mechanical study - millimetres'.ljust(80,b' ')+struct.pack('<I',len(t))+a.tobytes())
def box(c,s):
 v=np.array([[x,y,z] for x in [-.5,.5] for y in [-.5,.5] for z in [-.5,.5]])*s+c
 f=np.array([[0,1,3],[0,3,2],[4,6,7],[4,7,5],[0,4,5],[0,5,1],[2,3,7],[2,7,6],[0,2,6],[0,6,4],[1,5,7],[1,7,3]])
 return v[f]
def cyl(c,r,h,N=48):
 t=[]
 for i in range(N):
  a,b=2*np.pi*i/N,2*np.pi*(i+1)/N
  p=np.array([r*np.cos(a),r*np.sin(a),-h/2])+c;q=np.array([r*np.cos(b),r*np.sin(b),-h/2])+c
  P=p+[0,0,h];Q=q+[0,0,h]
  t += [[p,q,Q],[p,Q,P],[np.array(c)+[0,0,-h/2],q,p],[np.array(c)+[0,0,h/2],P,Q]]
 return np.array(t)
parts=[]
def add(name,t,color,confidence):
 parts.append(dict(name=name,tri=t,color=color,confidence=confidence))
def boardpos(x,y,z): return np.array([x-167.9,134.66-y,z])
orig=OUT/'Original_STLs';orig.mkdir(exist_ok=True)
for p in (ROOT/'Assets'/'PCB').glob('*.stl'): shutil.copy2(p,orig/p.name)
for p in (ROOT/'Assets').glob('*.stl'): shutil.copy2(p,orig/p.name)
# Preserved local audit inputs travel with this package; do not overwrite them.
bottom=load(ROOT/'Assets/PCB/NanoTX PCB Version Bottom.stl')
top=load(ROOT/'Assets/PCB/NanoTX PCB Version Top.stl')+np.array([126.439,8.9,0])
board=load(OUT/'Bare_board_original.stl')+[-167.9,134.66,3]
spacer=load(ROOT/'Assets/PCB/NanoTX PCB Spacer.stl')
add('original_bottom_shell',bottom,'#82929e','source mesh; registration inferred')
add('original_top_shell_registered',top,'#bcc8d0','source mesh; translation inferred by bounds')
add('actual_bare_board_registered',board,'#267b56','source mesh; placement inferred')
add('original_spacer',spacer,'#bba678','source mesh')
for label,x,y,rot in [('right',150.7,90.55,0),('left',102.75,90.65,180)]:
 c=boardpos(x,y,0)
 add('RS13_PS5_TMR_'+label+'_body_ENVELOPE',box(c+[0,0,10.56],[13.15,13.15,12.1]),'#aeb8bf','approximate body; footprint XY only')
 # sensor bulges follow footprint rotation; visually distinguished from metal body
 sign=1 if rot==0 else -1
 add('RS13_'+label+'_sensor_ENVELOPES',np.concatenate([box(c+[sign*8,0,9.3],[2.85,8,9]),box(c+[0,-sign*8.8,9.3],[8.6,4,9])]),'#d89729','approximate PS5 sensor regions; not vendor CAD')
 add('RS13_'+label+'_shaft_ENVELOPE',cyl(c+[0,0,20.3],2.3,11.6),'#505d68','neutral-position shaft; approximate')
# Module stack: under ESP32. RF and converter placed side-by-side to avoid inventing extra components.
add('Cyclone_nano_RX_as_TX_ENVELOPE',box(boardpos(128.7,85.1,6.4),[11.2,18.2,3.5]),'#377daa','PCB footprint XY; approximate populated height')
add('TPS63802_MODULE_ENVELOPE',box(boardpos(126.55,98.5,6.4),[10.3,7.6,3.5]),'#ca6653','PCB footprint XY; approximate populated height')
add('ESP32_C3_OLED_PCB_ENVELOPE',box(boardpos(126.51,89.62,13.0),[20,25,1.6]),'#71509c','footprint XY; approximate PCB and stack height')
add('OLED_carrier_ENVELOPE',box(boardpos(126.51,85.06,15.35),[12,11,3.1]),'#283443','photo/window-informed only; no exact display CAD')
add('OLED_active_face_ENVELOPE',box(boardpos(126.51,85.06,17.0),[10,6,.2]),'#152c3e','approximate active face centered toward source window')
add('USB_C_ENVELOPE',box(boardpos(126.51,103.12,15.0),[9,7,3]),'#ced7da','footprint position and width; approximate depth/height')
for name,x,y in [('R1_10K',140,87.44),('R2_20K',140,95.34)]:
 add(name+'_existing_ENVELOPE',box(boardpos(x,y-2.54,5.41),[1.6,3.6,1.6]),'#dcbe86','existing axial DIN0204 footprint; approximate leads omitted')
# Low-risk printable refinement: independent RS13 body opening comparator, not modified enclosure.
# Three rectangular ring gauges, 13.35/13.55/13.75 mm, 2.0 mm thickness, disconnected intentionally.
gauges=[]
for i,opening in enumerate([13.35,13.55,13.75]):
 w=opening+6; cx=i*23
 # One connected ring boundary, no internal rail faces or boolean dependencies.
 outer=np.array([[-w/2,-w/2],[w/2,-w/2],[w/2,w/2],[-w/2,w/2]])+[cx,0]
 inner=np.array([[-opening/2,-opening/2],[opening/2,-opening/2],[opening/2,opening/2],[-opening/2,opening/2]])+[cx,0]
 v=np.array([np.r_[p,z] for z in [0,2] for ring in [outer,inner] for p in ring]);f=[]
 for k in range(4):
  q=(k+1)%4
  f.extend([[k,q,8+q],[k,8+q,8+k],[4+k,12+q,4+q],[4+k,12+k,12+q],[8+k,8+q,12+q],[8+k,12+q,12+k],[k,4+q,q],[k,4+k,4+q]])
 gauges.append(v[np.array(f)])
save_stl(OUT/'RS13_body_fit_gauge_13p35_13p55_13p75.stl',np.concatenate(gauges))
save_stl(OUT/'Populated_assembly.stl',np.concatenate([p['tri'] for p in parts]))
save_stl(OUT/'Bare_board_registered.stl',board)
# Separate named OBJ objects and portable MTL.
obj=['# millimetres; source parts plus approximate envelopes','mtllib Populated_assembly.mtl'];mtl=[];idx=1
for p in parts:
 name=p['name']; t=p['tri'];rgb=matplotlib.colors.to_rgb(p['color'])
 obj+=['o '+name,'usemtl '+name]+['v %.6f %.6f %.6f'%tuple(v) for v in t.reshape(-1,3)]+['f %d %d %d'%(i,i+1,i+2) for i in range(idx,idx+len(t)*3,3)];idx+=len(t)*3
 mtl+=['newmtl '+name,'Kd %.4f %.4f %.4f'%rgb,'Ka 0.12 0.12 0.12','Ks 0.08 0.08 0.08','Ns 15','d 1','']
(OUT/'Populated_assembly.obj').write_text('\n'.join(obj)+'\n');(OUT/'Populated_assembly.mtl').write_text('\n'.join(mtl)+'\n')
# Engineering visualization: numeric axis mapping, no invented photorealistic parts.
fig=plt.figure(figsize=(16,11),facecolor='#f5f6f7')
views=[('Front / OLED +Z (shells hidden)',90,-90,True,False),('Rear -Z (shells hidden)',-90,90,True,False),('Isometric populated interior (shells hidden)',35,-60,True,False),('Side +Y (shells hidden)',0,90,True,False)]
for j,(title,elev,azim,hide,explode) in enumerate(views):
 ax=fig.add_subplot(2,2,j+1,projection='3d',computed_zorder=False); ax.set_facecolor('#f5f6f7')
 for p in parts:
  if p['name']=='original_top_shell_registered' or (hide and p['name']=='original_bottom_shell'):continue
  t=p['tri'];co=Poly3DCollection(t,facecolor=p['color'],edgecolor='none',linewidth=0,alpha=1,zsort='average');co.set_zorder(30+(1 if elev>=0 else -1)*t[:,:,2].mean());ax.add_collection3d(co)
 ax.set_xlim(-84,2);ax.set_ylim(26,65);ax.set_zlim(0,28);ax.set_box_aspect([86,39,28]);ax.view_init(elev=elev,azim=azim);ax.set_title(title,fontsize=12,pad=8);ax.set_xlabel('X mm');ax.set_ylabel('Y mm');ax.set_zlabel('Z mm')
 ax.set_xticks([-80,-60,-40,-20,0]);ax.set_yticks([30,45,60]);ax.set_zticks([0,10,20])
 if elev in [90,-90]:ax.set_zticks([]);ax.set_zlabel('')
fig.suptitle('NanoTX mechanical study — actual board + original shells; colored electronics are approximate envelopes',fontsize=15)
fig.tight_layout();fig.savefig(OUT/'Assembly_multiview.png',dpi=150);plt.close(fig)
# Source shell registration view supports visual orientation audit.
fig=plt.figure(figsize=(13,7))
for j,(title,t) in enumerate([('Bottom: +Z view',bottom),('Top registered: +Z view',top)]):
 ax=fig.add_subplot(1,2,j+1);from matplotlib.collections import PolyCollection
 ax.add_collection(PolyCollection(t[:,:,:2],facecolor='#b1c4d3',edgecolor='#44525b',linewidth=.07));ax.autoscale();ax.set_aspect('equal');ax.set_title(title);ax.set_xlabel('X mm');ax.set_ylabel('Y mm')
fig.tight_layout();fig.savefig(OUT/'Shell_registration_check.png',dpi=130);plt.close(fig)
metadata=[]
for p in parts:
 v=p['tri'].reshape(-1,3);metadata.append(dict(name=p['name'],confidence=p['confidence'],bounds_mm=[v.min(0).tolist(),v.max(0).tolist()],triangles=len(p['tri'])))
(OUT/'Assembly_manifest.json').write_text(json.dumps(dict(units='mm',board_translation_mm=[-167.9,134.66,3],top_translation_mm=[126.439,8.9,0],parts=metadata),indent=2)+'\n')
print('Wrote',OUT);print('Assembly bounds',np.min([p['tri'].reshape(-1,3).min(0) for p in parts],0),np.max([p['tri'].reshape(-1,3).max(0) for p in parts],0));print('Parts',len(parts))
