# Gera docs/panel_preview.png com as mesmas coordenadas do PluginEditor.cpp (nao e uma captura de tela do JUCE).
from PIL import Image, ImageDraw, ImageFont
import math, os
W,H=1040,640; S=2
img=Image.new('RGB',(W*S,H*S)); d=ImageDraw.Draw(img,'RGBA')
def sc(*v): return [int(x*S) for x in v]
def font(size,bold=False,mono=False):
    n=('DejaVuSansMono-Bold.ttf' if bold else 'DejaVuSansMono.ttf') if mono else ('DejaVuSans-Bold.ttf' if bold else 'DejaVuSans.ttf')
    return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/'+n,int(size*S))
def rr(x,y,w,h,r,fill=None,outline=None): d.rounded_rectangle(sc(x,y,x+w,y+h),radius=int(r*S),fill=fill,outline=outline)
def text(x,y,t,f,fill,anchor='la'): d.text((x*S,y*S),t,font=f,fill=fill,anchor=anchor)
for yy in range(H):
    t=yy/H; d.line([(0,yy*S),(W*S,yy*S)],fill=(int(0x2a+(0x13-0x2a)*t),int(0x2d+(0x15-0x2d)*t),int(0x34+(0x19-0x34)*t)),width=S)
for (x,y) in [(14,14),(W-14,14),(14,H-14),(W-14,H-14)]:
    d.ellipse(sc(x-5,y-5,x+5,y+5),fill=(12,13,15)); d.ellipse(sc(x-3.5,y-3.5,x+3.5,y+3.5),fill=(90,96,106))
acc=(0x35,0xd6,0xc8)
text(28,10,'D-70 CLONE',font(34,True),(241,244,246))
text(30,54,'SUPER LA SYNTHESIZER  -  64 PERFORMANCES  -  RHYTHM PART',font(10,True),acc)
text(1012,54,'PCM + TVF / TVA  -  CHORUS / REVERB',font(10,True),(126,135,145),'ra')
d.rectangle(sc(28,76,1012,77),fill=acc+(128,))
rr(22,82,572,274,12,fill=(0,0,0,90)); rr(28,86,560,262,9,fill=(5,6,7)); rr(35,93,546,248,5,fill=(18,52,38))
d.rectangle(sc(47,101,569,125),fill=(201,255,184)); text(53,104,'PERFORMANCE  01 / 64',font(12.5,True,True),(11,34,24))
text(47,132,'D Piano+ 1',font(26,True,True),(201,255,184))
lines=['P1  Ch 1  GrandPf Sw  Lv127','P2  Ch 2  GrandPf Sw  Lv127','P3  Ch 3  Strings     Lv127','P4  Ch 4  Dual Clav   Lv127','P5  Ch 5  Mix Brass   Lv127','R   Ch10  Rhythm Kit  Lv127','REV Hall 2      Lv12','CHO Chorus 1    Lv31']
act=[0.9,0,0.55,0,0.2,0]
for i,l in enumerate(lines):
    y=178+i*19.5; text(47,y,l,font(12.5,False,True),(201,255,184) if i<6 else (160,205,150))
    if i<6: d.rectangle(sc(507,y+3,569,y+15),fill=(201,255,184,36)); d.rectangle(sc(507,y+3,507+62*act[i],y+15),fill=(201,255,184))
for yy in range(94,340,3): d.line(sc(35,yy,581,yy),fill=(0,0,0,26),width=1)
rr(35,93,546,110,5,fill=(255,255,255,9))
def btn(x,y,w,h,t,col=(58,62,71)):
    rr(x,y,w,h,5,fill=col,outline=(0,0,0)); d.text(((x+w/2)*S,(y+h/2)*S),t,font=font(h*0.42,True),fill=(230,234,238),anchor='mm')
btn(28,360,96,30,'< PREV'); btn(132,360,96,30,'NEXT >'); btn(236,360,140,30,'PERFORMANCES'); btn(384,360,116,30,'LOAD LIBRARY'); btn(508,360,80,30,'PANIC',(106,47,43))
text(28,398,'64 performances, 128 patches, 489 samples',font(10),(170,178,186))
rr(604,84,416,272,8,fill=(26,28,33),outline=(10,11,13))
def section(t,y): text(618,y,t,font(9,True),acc); d.rectangle(sc(790,y+7,1008,y+8),fill=(46,50,57))
section('OUTPUT / EFFECTS / TIME',90); section('TONE SHAPING / ENVELOPE',226)
labels=['MASTER','REVERB','CHORUS','TUNE','TIME','CUTOFF','RESO','ATTACK','DECAY','RELEASE']
vals=['80%','100%','100%','+0 c','x1.00','+0.0 oct','+0','x1.00','x1.00','x1.00']; pos=[0.8,0.67,0.67,0.5,0.5,0.5,0.5,0.5,0.5,0.5]
for i in range(10):
    cx=612+(i%5)*80; cy=106 if i<5 else 242
    d.text(((cx+40)*S,(cy+7)*S),labels[i],font=font(9,True),fill=(199,205,211),anchor='mm')
    c=(cx+40,cy+14+36); r=32; a0=math.pi*1.2; a1=math.pi*2.8; ang=a0+pos[i]*(a1-a0)
    pt=lambda rad,a:(c[0]+rad*math.sin(a),c[1]-rad*math.cos(a))
    arc=lambda aa,bb:[tuple(v*S for v in pt(r-2,aa+(bb-aa)*k/40)) for k in range(41)]
    d.line(arc(a0,a1),fill=(13,14,16),width=int(4*S)); d.line(arc(a0,ang),fill=acc,width=int(3*S))
    kr=r*0.74; d.ellipse(sc(c[0]-kr+1.5,c[1]-kr+3,c[0]+kr+1.5,c[1]+kr+3),fill=(0,0,0,140))
    d.ellipse(sc(c[0]-kr,c[1]-kr,c[0]+kr,c[1]+kr),fill=(60,64,72),outline=(11,12,14)); d.ellipse(sc(c[0]-kr*0.85,c[1]-kr*0.9,c[0]+kr*0.85,c[1]+kr*0.5),fill=(78,83,92,120))
    p0=pt(kr*0.4,ang); p1=pt(kr*0.92,ang); d.line([(p0[0]*S,p0[1]*S),(p1[0]*S,p1[1]*S)],fill=(244,247,249),width=int(3.2*S))
    d.text(((cx+40)*S,(cy+14+92-9)*S),vals[i],font=font(10),fill=(217,226,230),anchor='mm')
text(612,368,'KBD CH',font(10,True),(199,205,211)); rr(676,360,90,30,4,fill=(34,37,43),outline=(74,79,88)); text(686,368,'Ch 1',font(11),(230,234,238))
text(808,368,'OUT',font(10,True),(199,205,211),'ra'); rr(812,360,200,30,4,fill=(10,11,13))
for lvl,y0 in [(0.62,364),(0.55,377)]:
    for k in range(24):
        u=k/24; col=(255,90,78) if u>0.9 else ((255,211,78) if u>0.72 else (59,224,138)); d.rectangle(sc(816+k*8.1,y0,816+k*8.1+6.2,y0+9),fill=col if u<lvl else col+(30,))
btn(612,394,34,24,'-'); btn(774,394,34,24,'+'); d.text((710*S,406*S),'OCTAVE  +0',font=font(11,True),fill=(170,178,186),anchor='mm')
def wheel(x,val,bip,label):
    rr(x,440,44,168,7,fill=(8,9,11)); rr(x+5,445,34,158,5,fill=(60,64,72))
    for yy in range(449,600,6): d.line(sc(x+7,yy,x+37,yy),fill=(0,0,0,115),width=1)
    p=(val+1)/2 if bip else val; yy=603-6-p*(158-12); rr(x+6,yy-3,32,6,2,fill=acc)
    d.text(((x+22)*S,620*S),label,font=font(9,True),fill=(199,205,211),anchor='mm')
wheel(36,0.0,True,'PITCH'); wheel(96,0.25,False,'MOD')
rr(150,474,876,142,6,fill=(8,9,11))
white=[0,2,4,5,7,9,11]; kx,ky,kw,kh=156,480,24,130; wi=0; pressed={60,64,67}
for n in range(36,97):
    if n%12 in white:
        x=kx+wi*kw; d.rectangle(sc(x,ky,x+kw-1,ky+kh),fill=(150,235,228) if n in pressed else (242,244,245),outline=(154,161,168)); wi+=1
wi=0
for n in range(36,97):
    if n%12 in white:
        if n<96 and (n+1)%12 not in white:
            x=kx+wi*kw+kw*0.68; d.rectangle(sc(x,ky,x+kw*0.62,ky+kh*0.62),fill=(21,23,26))
        wi+=1
img.resize((W,H),Image.LANCZOS).save(os.path.join(os.path.dirname(os.path.abspath(__file__)),'panel_preview.png'))
