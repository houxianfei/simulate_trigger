import csv, json, uuid, math
from pathlib import Path
import pcbnew as p

ROOT = Path(__file__).resolve().parent
NAME = 'lvcmos_lvds_2ch'
LIB = Path(r'C:\Program Files\KiCad\10.0\share\kicad\footprints')
def uid(s):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, NAME+'/'+s))
def q(s):
    return json.dumps(s, ensure_ascii=False)
def write(name,s):
    (ROOT/name).write_text(s,encoding='utf-8')
def mm(x):
    return p.FromMM(x)
def vec(x,y):
    return p.VECTOR2I(mm(x),mm(y))

# Each symbol pin carries the board net explicitly, including the TVS feed-through pads.
parts = {}
def part(ref, value, fp, pins, pos, rotation=0, schematic=(0,0), mpn=''):
    parts[ref] = dict(value=value, fp=fp, pins=pins, pos=pos, rotation=rotation, sch=schematic, mpn=mpn)
def pin(name,net,kind='passive'):
    return (name,net,kind)
wire4=['+3V3','GND','TRIG_IN','DIR_IN']
wire6=['TRIG+','TRIG-','GND','DIR+','DIR-','GND']
for ref,count,nets,pos,rot,sch in [('J1',4,wire4,(6.65,2.15),0,(55,65)),('J2',6,wire6,(14.65,15.85),180,(205,82))]:
    part(ref,'Wire pads '+str(count),f'LVDS:Wire_{count}',{i:pin(n,n) for i,n in enumerate(nets,1)},pos,rot,sch)
for i,(name,x,sy) in enumerate([('TRIG',14.35,75),('DIR',6.9,113)],1):
    part(f'U{i}','SN65LVDS1DBVR','Package_TO_SOT_SMD:SOT-23-5',
         {1:pin('VCC','+3V3','power_in'),2:pin('GND','GND','power_in'),3:pin('Z',name+'-','output'),4:pin('Y',name+'+','output'),5:pin('D',name+'_D','input')},
         (x,7.15),0,(125,sy),'SN65LVDS1DBVR')
    part(f'C{i}','100n','Capacitor_SMD:C_0603_1608Metric',{1:pin('1','+3V3'),2:pin('2','GND')},(x-2.9 if i==1 else 4.05,5.65),-90,(58,110+14*i),'GRM188R71C104KA01D')
    for j,(val,nets,pos,rot) in enumerate([('33R',(name+'_IN',name+'_D'),((x+1.14,3.55) if i==1 else (8.55,4.25)),(-90 if i==1 else 180)),('100k',(name+'_IN','GND'),((14.99,1.26) if i==1 else (9.95,6.65)),(180 if i==1 else -90))],1):
        part(f'R{2*i+j-2}',val,'Resistor_SMD:R_0603_1608Metric',
             {1:pin('1',nets[0]),2:pin('2',nets[1])},pos,rot,(85,sy-7+14*(j-1)),{'33R':'RC0603FR-0733RL','100k':'RC0603FR-07100KL'}[val])
part('C3','4.7u','Capacitor_SMD:C_0805_2012Metric',{1:pin('1','+3V3'),2:pin('2','GND')},(3.7,9.0),-90,(58,110),'GRM21BR71A475KA73L')
esd=['TRIG+','TRIG-','GND','DIR+','DIR-','DIR-','DIR+','GND','TRIG-','TRIG+']
part('U3','TPD4E05U06DQAR','Package_SON:USON-10_2.5x1.0mm_P0.5mm',
     {i:pin(('GND' if n=='GND' else n if i<=5 else 'NC_'+str(i)),n,'power_in' if n=='GND' else 'passive') for i,n in enumerate(esd,1)},(11.27,11.05),-90,(165,103),'TPD4E05U06DQAR')
for i,x in enumerate([4.15,15.15],1):
    part(f'H{i}','NPTH 2.2mm','LVDS:Mount_2.2',{},(x,12.15),0,(200,119+13*i))

# Local symbol library and identically embedded symbol definitions.
symbols=[]
instances=[]
wires=[]
def symtext(ref,d):
    pins=list(d['pins'].items())
    if ref in ('U1','U2'): sides=[[pins[i] for i in (4,0,1)],[pins[i] for i in (3,2)]]
    elif ref=='U3': sides=[pins[:5],list(reversed(pins[5:]))]
    elif ref.startswith(('R','C')): sides=[pins[:1],pins[1:]]
    elif ref=='J2': sides=[pins,[]]
    else: sides=[[],pins]
    h=max(2.54,max(map(len,sides))*1.27+0.635)
    xwidth=6.35 if ref.startswith('U') else 2.54
    if ref.startswith('J'): xwidth=3.81
    body=f'(rectangle (start {-xwidth} {h}) (end {xwidth} {-h}) (stroke (width 0.254) (type default)) (fill (type background)))'
    entries=[]
    for side,ps in zip((-1,1),sides):
        for j,(num,(name,net,kind)) in enumerate(ps):
            y=round((len(ps)-1-2*j)*1.27,3)
            x=side*(xwidth+2.54)
            entries.append((num,net,x,y,side))
            body+=f'(pin {kind} line (at {x} {y} {0 if side<0 else 180}) (length 2.54) (name {q(name if ref.startswith("U") else "~")} (effects (font (size 0.95 0.95)))) (number "{num}" (effects (font (size 0.85 0.85)))))'
    return h, body, entries
def prop(n,v,x,y,hide=False):
    return f'(property {q(n)} {q(v)} (at {x} {y} 0) (effects (font (size 1.1 1.1)) {"(hide yes)" if hide else ""}))'
def flags(embedded=False): return ''
for ref,d in parts.items():
    h,body,pins=symtext(ref,d)
    key=ref+'_'+d['value'].replace(' ','_')
    def definition(prefix):
        return f'(symbol "{prefix}{key}" (pin_names (offset 0.45)) (in_bom {"yes" if d["mpn"] else "no"}) (on_board yes) '+prop('Reference',ref.rstrip('123456'),0,0)+prop('Value',d['value'],0,0)+prop('Footprint',d['fp'],0,0,True)+f'(symbol "{key}_0_1" {body}))'
    symbols.append((definition(''),definition('LVDS:')))
    x,y=(round(v/1.27)*1.27 for v in d['sch'])
    entries=''.join(f'(pin "{num}" (uuid "{uid(ref+str(num))}"))' for num,*_ in pins)
    instances.append(f'(symbol (lib_id "LVDS:{key}") (at {x} {y} 0) (unit 1) (in_bom {"yes" if d["mpn"] else "no"}) (on_board yes) (dnp no) (uuid "{uid(ref)}") '+prop('Reference',ref,x,y-h-3.1)+prop('Value',d['value'],x,y-h-1.6)+prop('Footprint',d['fp'],x,y,True)+entries+f'(instances (project "{NAME}" (path "/{uid("root")}" (reference "{ref}") (unit 1)))))')
    for num,net,dx,dy,side in pins:
        a,b=round(x+dx,3),round(y-dy,3)
        end=round(a+side*5.08,3)
        wires.append(f'(wire (pts (xy {a} {b}) (xy {end} {b})) (stroke (width 0) (type default)) (uuid "{uid(ref+str(num)+"wire")}"))')
        wires.append(f'(label {q(net)} (at {end} {b} {0 if side<0 else 180}) (effects (font (size 1 1)) (justify left bottom)) (uuid "{uid(ref+str(num)+"label")}"))')
# Power flags at the incoming wire nets.
flagdef='(symbol "PowerFlag" (power) (pin_numbers (hide yes)) (pin_names (hide yes)) (in_bom no) (on_board no) '+prop('Reference','#FLG',0,0,True)+prop('Value','PWR_FLAG',0,3.5)+ '(symbol "PowerFlag_0_1" (polyline (pts (xy 0 0) (xy 0 1.27) (xy -1.27 1.905) (xy 0 2.54) (xy 1.27 1.905) (xy 0 1.27)) (stroke (width 0) (type default)) (fill (type none))) (pin power_out line (at 0 0 90) (length 0) (name "pwr") (number "1"))))'
symbols.append((flagdef,flagdef.replace('"PowerFlag"','"LVDS:PowerFlag"',1)))
for i,net in enumerate(wire4[:2],1):
    x,y=50.8+i*12.7,88.9
    ref=f'#FLG0{i}'
    instances.append(f'(symbol (lib_id "LVDS:PowerFlag") (at {x} {y} 0) (unit 1) (in_bom no) (on_board no) (dnp no) (uuid "{uid(ref)}") '+prop('Reference',ref,x,y,True)+prop('Value','PWR_FLAG',x,y-4)+f'(pin "1" (uuid "{uid(ref+"p")}")) (instances (project "{NAME}" (path "/{uid("root")}" (reference "{ref}") (unit 1)))))')
    wires.append(f'(label {q(net)} (at {x} {y} 0) (effects (font (size 1 1)) (justify left bottom)) (uuid "{uid(ref+"l")}"))')
notes=[]
for s,x,y,size in [
    ('TWO-CHANNEL 3.3 V LVCMOS TO LVDS',128,40,2.8),
    ('DaVinci Pro J4  /  LCG-M4K camera  /  REV 1.0',128,46,1.5),
    ('FPGA INPUT',54,53,1.5),('TRIGGER DRIVER',123,56,1.5),
    ('DIRECTION DRIVER',123,97,1.5),('CAMERA OUTPUT',205,68,1.5),
    ('SUPPLY DECOUPLING',59,101,1.5),('OUTPUT ESD',165,90,1.5),
    ('J1: 3.3 V ONLY   |   Point-to-point, DC coupled',65,158,1.25),
    ('100 ohm termination at receiver only. Verify camera termination before connection.',82,165,1.25),
    ('J2: Trigger to Line0 (3/4); Direction to Line3 (6/7); returns to 1/5.',79,172,1.25)]:
    notes.append(f'(text {q(s)} (at {x} {y} 0) (effects (font (size {size} {size}))) (uuid "{uid(s)}"))')
write('LVDS.kicad_sym','(kicad_symbol_lib (version 20231120) (generator kicad_symbol_editor)\n'+'\n'.join(a for a,b in symbols)+')')
write('sym-lib-table','(sym_lib_table (version 7) (lib (name "LVDS") (type "KiCad") (uri "${KIPRJMOD}/LVDS.kicad_sym") (options "") (descr "Board symbols")))')
write('fp-lib-table','(fp_lib_table (version 7) (lib (name "LVDS") (type "KiCad") (uri "${KIPRJMOD}/LVDS.pretty") (options "") (descr "Wire pads and mounting hole")))')
write(NAME+'.kicad_sch',f'(kicad_sch (version 20250114) (generator eeschema) (uuid "{uid("root")}") (paper "A4") (title_block (title "LVCMOS to LVDS - Trigger / Direction") (rev "1.0")) (lib_symbols '+ '\n'.join(b for a,b in symbols)+')\n'+'\n'.join(notes+wires+instances)+')')
for count in (4,6):
    pads=' '.join(f'(pad "{i+1}" smd rect (at {2.0*i} 0) (size 1.2 2.2) (layers "F.Cu" "F.Mask"))' for i in range(count))
    write(f'LVDS.pretty/Wire_{count}.kicad_mod',f'(footprint "Wire_{count}" (version 20241229) (generator pcbnew) (layer "F.Cu") (attr smd exclude_from_bom exclude_from_pos_files) (fp_rect (start -.85 -1.35) (end {2.0*(count-1)+.85} 1.35) (stroke (width 0.05) (type default)) (fill none) (layer "F.CrtYd")) {pads})')
write('LVDS.pretty/Mount_2.2.kicad_mod','(footprint "Mount_2.2" (version 20241229) (generator pcbnew) (layer "F.Cu") (attr exclude_from_bom exclude_from_pos_files) (pad "" np_thru_hole circle (at 0 0) (size 2.2 2.2) (drill 2.2) (layers "*.Cu" "*.Mask")) (fp_circle (center 0 0) (end 1.35 0) (stroke (width 0.05) (type default)) (fill none) (layer "F.CrtYd")))')
board=p.BOARD()
board.SetCopperLayerCount(2)
board.GetDesignSettings().SetBoardThickness(mm(.8))
board.GetDesignSettings().m_SolderMaskExpansion=mm(.025)
board.GetDesignSettings().m_SolderMaskMinWidth=mm(.075)
nets={}
for net in sorted({n for d in parts.values() for _,n,_ in d['pins'].values()}):
    nets[net]=p.NETINFO_ITEM(board,'/'+net)
    board.Add(nets[net])
pads={}
for ref,d in parts.items():
    lib,fp=d['fp'].split(':')
    f=p.FootprintLoad(str(ROOT/'LVDS.pretty' if lib=='LVDS' else LIB/(lib+'.pretty')),fp)
    f.SetFPIDAsString(d['fp'])
    f.SetReference(ref)
    f.SetValue(d['value'])
    f.SetPosition(vec(50+d['pos'][0],50+d['pos'][1]))
    f.SetOrientationDegrees(d['rotation'])
    path=p.KIID_PATH()
    path.push_back(p.KIID(uid('root')))
    path.push_back(p.KIID(uid(ref)))
    f.SetPath(path)
    f.Reference().SetVisible(False)
    f.Value().SetVisible(False)
    board.Add(f)
    for pad in f.Pads():
        num=pad.GetNumber()
        if num:
            pad.SetNet(nets[d['pins'][int(num)][1]])
            pads[f'{ref}.{num}']=tuple(round(p.ToMM(v)-50,4) for v in (pad.GetPosition().x,pad.GetPosition().y))
def at(pt):
    x,y=pads[pt] if isinstance(pt,str) else pt
    return vec(x+50,y+50)
def route(net,*pts,width=.20,layer=p.F_Cu):
    for a,b in zip(pts,pts[1:]):
        if at(a)==at(b): continue
        t=p.PCB_TRACK(board)
        t.SetStart(at(a));t.SetEnd(at(b));t.SetWidth(mm(width));t.SetLayer(layer);t.SetNet(nets[net]);board.Add(t)
def via(pt,net='GND'):
    v=p.PCB_VIA(board)
    v.SetPosition(at(pt));v.SetWidth(mm(.6));v.SetDrill(mm(.3));v.SetViaType(p.VIATYPE_THROUGH);v.SetLayerPair(p.F_Cu,p.B_Cu);v.SetNet(nets[net]);board.Add(v)
for a,b in zip([(2.65,0),(16.65,0),(16.65,18),(2.65,18)],[(16.65,0),(16.65,18),(2.65,18),(2.65,0)]):
    edge=p.PCB_SHAPE(board)
    edge.SetShape(p.SHAPE_T_SEGMENT);edge.SetStart(at(a));edge.SetEnd(at(b));edge.SetLayer(p.Edge_Cuts);edge.SetWidth(mm(.05));board.Add(edge)
def silk(s,x,y,size=.7,side=p.F_SilkS,rot=0):
    t=p.PCB_TEXT(board);t.SetText(s);t.SetPosition(at((x,y)));t.SetLayer(side)
    t.SetTextSize(vec(size,size));t.SetTextThickness(mm(.12));t.SetTextAngle(p.EDA_ANGLE(rot,p.DEGREES_T));t.SetMirrored(side==p.B_SilkS);board.Add(t)
for side in (p.F_SilkS,p.B_SilkS):
    for i,s in enumerate(['3V3','G','TRG','DIR']): silk(s,6.65+2.0*i,.53,.8,side)
    for i,s in enumerate(['T+','T-','G','D+','D-','G']): silk(s,14.65-2.0*i,14.10,.8,side)
    silk('LVDS 2CH',10.0,12.92,.8,side)
    silk('1',5.55,2.15,.8,side)
    silk('1',15.77,15.85,.8,side)
for ref,d in parts.items():
    if d['mpn']:
        x,y=d['pos']
        silk(ref,x,y,.7,p.F_Fab)
def zone(layer):
    z=p.ZONE(board);z.SetLayer(layer);z.SetNet(nets['GND']);z.SetLocalClearance(mm(.16))
    z.SetPadConnection(p.ZONE_CONNECTION_FULL);z.SetMinThickness(mm(.17));z.SetIslandRemovalMode(p.ISLAND_REMOVAL_MODE_ALWAYS)
    o=z.Outline();o.NewOutline()
    for pt in [(2.95,.3),(16.35,.3),(16.35,17.7),(2.95,17.7)]:
        a=at(pt);o.Append(a.x,a.y)
    board.Add(z)
def save():
    p.SaveBoard(str(ROOT/(NAME+'.kicad_pcb')),board)


route('+3V3','C3.1',(3.25,7.55),width=.24)
via((3.25,7.55),'+3V3')
route('+3V3',(4.05,4.1),(3.25,4.9),(3.25,7.55),width=.25,layer=p.B_Cu)
route('+3V3','J1.1',(6.65,3.48),width=.25)
via((6.65,3.48),'+3V3')
route('+3V3',(6.65,3.48),(7.47,4.30),(10.60,4.30),(10.80,4.1),(11.45,4.35),width=.25,layer=p.B_Cu)
for i,x in [(1,14.5),(2,6.9)]:
    r=2*i-1
    name='TRIG' if i==1 else 'DIR'
    cx=x-2.9 if i==1 else 4.05
    supply=(cx,4.35 if i==1 else 4.1)
    via(supply,'+3V3')
    route('+3V3',supply,f'C{i}.1',(x-2.3,4.875),(x-1.1375,6.0375),f'U{i}.1',width=.22)
    route('GND',f'C{i}.2',(cx,6.88 if i==2 else 7.15),width=.23);via((cx,6.88 if i==2 else 7.15))
    route('GND',f'U{i}.2',(x-.35,7.15),width=.22);via((x-.35,7.15))
    route(name+'_D',f'R{r}.2',(x+1.14,6.2),f'U{i}.5')
    if i==1: route(name+'_IN','R1.1',(15.49,1.26),'R2.1')
    else: route(name+'_IN','R3.1',(10,4.875),'R4.1')
    gp=(14.14,2.29) if i==1 else (pads[f'R{r+1}.2'][0],pads[f'R{r+1}.2'][1]+.72)
    route('GND',f'R{r+1}.2',gp);via(gp)
route('+3V3',(4.05,4.1),(4.67,3.48),(6.65,3.48),width=.25,layer=p.B_Cu)

route('TRIG_IN','J1.3',(10.65,.68),(10.90,.43),(15.15,.43),(15.49,.77),'R1.1')
route('DIR_IN','J1.4',(12.65,3.61),(10.015,3.61),'R3.1')
route('GND','J1.2',(8.45,3.50));via((8.45,3.50))
route('GND','C3.2',(3.7,10.55));via((3.7,10.55))
for name,x,ep,conn,sign in [
    ('TRIG',14.5,(2,1),(2,1),1),
    ('DIR',6.9,(5,4),(5,4),-1)]:
    idx=1 if name=='TRIG' else 2
    dest=11.27+sign*.75
    for j,pol in enumerate('-+'):
        offset=(-1,1)[j]
        a=f'U{idx}.{(3,4)[j]}'
        b=f'U3.{ep[j]}'
        c=f'U3.{11-ep[j]}'
        d=f'J2.{conn[j]}'
        net=name+pol
        ax,ay=pads[a]
        bx,by=pads[b]
        # Sweep toward the TVS, then enter its pads vertically.
        route(net,a,(ax,8.17),(bx,10.15),b,width=.15)
        route(net,b,c,width=.15)
        ex,ey=pads[c]
        dx,dy=pads[d]
        inner=offset!=sign
        # Inner track extends outward first, making room for the outer track.
        route(net,c,(ex,12.18),(dx,13.7),d,width=.15)
route('GND','U3.3',(11.27,9.65),width=.20);via((11.27,9.65))
route('GND','U3.8',(11.27,12.65),'J2.3',width=.20);via((11.27,12.65))
route('GND','J2.6',(4.65,13.86));via((4.65,13.86))
zone(p.B_Cu)
p.ZONE_FILLER(board).Fill(board.Zones())
save()
with (ROOT/'fabrication'/'BOM.csv').open('w',encoding='utf-8-sig',newline='') as out:
    writer=csv.writer(out)
    writer.writerow(['Designator','Value','Footprint','Manufacturer part number'])
    for ref,d in parts.items():
        if d['mpn']:
            writer.writerow([ref,d['value'],d['fp'].split(':')[1],d['mpn']])




















