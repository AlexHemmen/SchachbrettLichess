#!/usr/bin/env python3
"""Erzeugt alle 3D-Druckteile als STL.   pip install manifold3d numpy
Alle Masse in mm. Werte oben anpassen, Skript neu starten."""
import numpy as np, sys
from manifold3d import Manifold as M, CrossSection as CS

# ================= Parameter =================
P        = 27.5    # Feldgroesse (Raster)
H        = 4.5     # Hoehe des Bodens (nur Bauteile, keine Rinnen)
CELL_D   = 2.0     # Tiefe der Lichtbox ueber dem Boden (kleiner = Reed naeher an der Figur)
WALL     = 1.2     # Wandstaerke der Lichtbox
HT       = H + CELL_D
HM       = 13.0    # Hoehe des Bedienmoduls
CLR      = 0.15    # Spiel je Seite an der Schwalbenschwanz-Nut
MAG_D, MAG_H = 10.0, 2.0     # Magnet 10x2
MAG_TOL  = 0.2     # Aufmass Magnettasche
SEG      = 48
# =============================================

def box(x0,x1,y0,y1,z0,z1):
    return M.cube([x1-x0,y1-y0,z1-z0]).translate([x0,y0,z0])

def poly_prism(pts, z0, z1):
    return CS([np.array(pts,dtype=float)]).extrude(z1-z0).translate([0,0,z0])

def rotz(m, deg): return m.rotate([0,0,deg])

def save_stl(m, path):
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3].astype(np.float32)
    t = np.asarray(mesh.tri_verts)
    tri = v[t]
    n = np.cross(tri[:,1]-tri[:,0], tri[:,2]-tri[:,0])
    n = n/np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-12)
    rec = np.zeros(len(t), dtype=[('n','<f4',3),('v','<f4',(3,3)),('a','<u2')])
    rec['n']=n; rec['v']=tri
    with open(path,'wb') as f:
        f.write(b'schachbrett'.ljust(80,b' ')); f.write(np.uint32(len(t)).tobytes()); f.write(rec.tobytes())
    print(f'{path}: {len(t)} Dreiecke, {m.volume()/1000:.1f} cm3')

# ---------- Schwalbenschwanz ----------
T_ROOT, T_TIP, T_DEPTH = 7.0, 10.0, 3.0   # Breite an der Wurzel / Spitze, Tiefe
T_Z0 = 0.0                                # Unterkante Zunge (Kabelebene darunter)
G_Z0 = -1.0                                # Nutboden

def tongue_E():
    a=P/2
    body = poly_prism([(a-0.01,-T_ROOT/2),(a+T_DEPTH,-T_TIP/2),(a+T_DEPTH,T_TIP/2),(a-0.01,T_ROOT/2)], T_Z0, HT)
    bump = lambda s: M.sphere(0.45,16).translate([a+T_DEPTH/2, s*(T_ROOT+T_TIP)/4, HT-2.0])
    return body + bump(1) + bump(-1)

def groove_W():
    a=-P/2; c=CLR
    g = poly_prism([(a-1,-(T_ROOT/2+c)),(a,-(T_ROOT/2+c)),(a+T_DEPTH,-(T_TIP/2+c)),
                    (a+T_DEPTH,(T_TIP/2+c)),(a,(T_ROOT/2+c)),(a-1,(T_ROOT/2+c))], G_Z0, HT+1)
    dim = lambda s: M.sphere(0.6,16).translate([a+T_DEPTH/2, s*((T_ROOT+T_TIP)/4+c), HT-2.0])
    return g + dim(1) + dim(-1)

# ---------- Kachel (flach, Bauteile von oben sichtbar) ----------
LED_D = 12.2                      # runde LED-Platine 10 mm, Tasche von unten
CH_D   = 1.8                      # Tiefe der Kabelrinnen unten
CH_W   = 2.4                      # Breite der Kabelrinnen
HOLE_D = 1.2                      # Loecher fuer Beinchen
U = np.array([1,-1])/np.sqrt(2)   # Achse von Reed und Diode (Diagonale)
PERP = np.array([1,1])/np.sqrt(2)

def rod(c, length, width, z0, z1, along=U):
    """Rechteckige Tasche um Mittelpunkt c, laenglich entlang der Diagonale."""
    ang = np.degrees(np.arctan2(along[1], along[0]))
    return box(-length/2,length/2,-width/2,width/2,z0,z1).rotate([0,0,ang]).translate([c[0],c[1],0])

def hole(p, z0=-1.0, z1=None):
    return M.cylinder((z1 if z1 is not None else H)-z0, HOLE_D/2, HOLE_D/2, 16).translate([p[0],p[1],z0])

def channel(pts, w=CH_W):
    """Rinne unten entlang eines Linienzugs (Rechtecke je Segment + runde Ecken)."""
    parts=[]
    for (x0,y0),(x1,y1) in zip(pts[:-1],pts[1:]):
        L=np.hypot(x1-x0,y1-y0); ang=np.degrees(np.arctan2(y1-y0,x1-x0))
        parts.append(box(0,L,-w/2,w/2,-1,CH_D).rotate([0,0,ang]).translate([x0,y0,0]))
    for (x,y) in pts:
        parts.append(M.cylinder(CH_D+1,w/2,w/2,24).translate([x,y,-1]))
    return sum(parts[1:],parts[0])

# Lage der Bauteile (Mittelpunkt der Kachel = 0,0)
# Reed genau in der Mitte, diagonal: Enden liegen so weit wie moeglich von den Nachbarfeldern weg.
LED_H   = 1.6                          # Hoehe des 5050-Chips ueber der Platine
SKIN    = 0.8                          # Deckhaut ueber der Platine, nur der Chip schaut durch
C_REED  = np.array([0.0, 0.0])
C_LED   = 8.5*PERP                     # LED-Platine (10 mm) unter der Haut, Chip nach oben
C_DIODE = np.array([-6.0, -6.0])       # Diode gegenueber, parallel zum Reed
REED_A  = C_REED + 8.4*U               # Beinchen-Loch Reed A -> Zeilen-Draht
REED_B  = C_REED - 8.4*U               # Beinchen-Loch Reed B -> Diode Anode
DIO_AN  = C_DIODE - 3.4*U
DIO_KA  = C_DIODE + 3.4*U              # Kathode (Ring) -> Spalten-Draht

def tile():
    """Einfache Kachel: Boden mit Bauteil-Taschen + offene Lichtbox. Keine Nasen, keine Rinnen."""
    t = box(-P/2,P/2,-P/2,P/2,0,HT)
    t = t - box(-P/2+WALL,P/2-WALL,-P/2+WALL,P/2-WALL,H,HT+1)
    cut = []
    # LED: nur der Chip (5,3 x 5,3) schaut oben durch die Haut, Platine von unten eingesetzt
    lx, ly = C_LED
    z_face = H - LED_H
    pocket = M.cylinder(H-SKIN+1, LED_D/2, LED_D/2, SEG).translate([lx,ly,-1])
    for x0,x1 in ((3.4,6.4),(-6.4,-3.4)):          # zwei Haltenasen fuer die Platine (innen, nicht seitlich)
        pocket = pocket - box(x0,x1,-1.0,1.0,z_face,H-SKIN+0.01).translate([lx,ly,0])
    cut.append(pocket)
    cut.append(box(lx-2.65, lx+2.65, ly-2.65, ly+2.65, H-SKIN-0.02, H+1))
    # Reed mittig, diagonal, Beinchen durch zwei Loecher nach unten
    cut.append(rod(C_REED, 17.8, 3.5, H-1.7, H+1))
    cut += [hole(REED_A, -1, H-1.6), hole(REED_B, -1, H-1.6)]
    # Diode: breiteres Loch (4,2 x 8,4) parallel zum Reed
    cut.append(rod(C_DIODE, 8.4, 4.2, H-1.5, H+1))
    cut += [hole(DIO_AN, -1, H-1.4), hole(DIO_KA, -1, H-1.4)]
    return t - sum(cut[1:], cut[0])

# ---------- Figuren ----------
def printable(pts):
    """Profil (r,z) so aendern, dass nach aussen nie flacher als 45 Grad ueberhaengt:
    statt einer waagerechten Stufe entsteht eine 45-Grad-Fase (stuetzenfrei druckbar)."""
    out=[tuple(pts[0])]; dz_shift=0.0
    for (r1,z1) in pts[1:]:
        r0,z0=out[-1]; z1=z1+dz_shift
        if r1-r0 > (z1-z0)+1e-9 and r1>r0 and not (z0<1e-9 and z1-dz_shift<1e-9):
            zc=z0+(r1-r0); dz_shift+=zc-z1; z1=zc
        out.append((r1,z1))
    return out

def lathe(pts):
    return CS([np.array(printable(pts),dtype=float)]).revolve(SEG)

BASE = [(0,0),(12,0),(12,2.0),(11.2,3.2),(8.2,4.0)]

def with_magnet(body):
    R = MAG_D/2+MAG_TOL/2
    cyl  = M.cylinder(MAG_H+0.3, R, R, SEG).translate([0,0,-0.01])
    cone = M.cylinder(R, R, 0.0, SEG).translate([0,0,MAG_H+0.3-0.01])   # 45-Grad-Decke, stuetzenfrei
    return body - cyl - cone

def sph(r,x,y,z): return M.sphere(r,SEG).translate([x,y,z])

def _d(p):                      # Anhebung durch die 45-Grad-Fasen
    return printable(p)[-1][1]-p[-1][1]

def pawn():
    p = BASE+[(5.0,6.0),(3.4,12),(3.8,14.5),(6.2,15.2),(6.2,16.4),(3.6,17.2),(0,17.2)]
    b = lathe(p)
    return b + sph(5.3,0,0,21.5+_d(p))

def rook():
    p = BASE+[(6.5,8),(6.5,26),(8.8,26.6),(8.8,32),(0,32)]
    b = lathe(p); top = 32+_d(p)
    slot = box(-1.6,1.6,-10,10,top-3.5,top+1)
    return b - slot - rotz(slot,90)

def bishop():
    p = BASE+[(5.2,7),(3.8,14),(4.6,16),(7.0,17.6),(7.0,19.4),(6.4,25),(4.2,31),(2.0,35.5),(0,37)]
    b = lathe(p); d = _d(p)
    b = b + sph(2.0,0,0,38.0+d)
    slit = box(-0.5,0.5,0,10,28,36).rotate([0,0,0])
    slit = slit.rotate([35,0,0]).translate([0,-2.5,26+d])
    return b - slit

def queen():
    p = BASE+[(5.5,8),(4.0,18),(4.8,21),(8.0,23),(8.0,24.6),(6.0,25.4),(5.0,27),(7.6,38),(7.8,40.2),(0,40.2)]
    b = lathe(p); d = _d(p)
    for k in range(8):
        a = k*np.pi/4
        b = b + sph(1.7, 6.0*np.cos(a), 6.0*np.sin(a), 41.0+d)
    return b + sph(3.3,0,0,43.5+d)

def king():
    p = BASE+[(5.5,8),(4.0,18),(4.8,21),(8.0,23),(8.0,24.6),(6.0,25.4),(5.0,27),(7.6,38),(7.8,40.2),(0,40.2)]
    b = lathe(p); d = _d(p)
    arm = poly_prism([(-5,49+d),(5,49+d),(1.5,45.5+d),(-1.5,45.5+d)], -1.5, 1.5).rotate([90,0,0])   # Unterseite 45 Grad
    cross = box(-1.5,1.5,-1.5,1.5,40+d,53+d) + arm
    return b + cross

def knight():
    b = lathe(BASE+[(5.8,8),(5.4,13),(6.0,14.5),(0,14.5)])
    s = lambda r,x,y,z: sph(r,x,y,z)
    neck = M.batch_hull([s(5.3,0,0,14.5), s(3.9,0,-1.5,30)])
    head = M.batch_hull([s(3.9,0,-1.5,30), s(2.5,0,6.5,27), s(1.6,0,-4.5,35.5)])
    return b + neck + head + s(2.6,0,8.2,27.4)

# ---------- Bedienmodul ----------
def module(depth=45.0, wall=2.0):
    W = 8*P
    # Koordinaten: Zungen an Kante y=+depth/2 (Richtung Brett), Spieler sitzt bei -y
    t = box(-W/2,W/2,-depth/2,depth/2,0,HM)
    cav = box(-W/2+wall,W/2-wall,-depth/2+wall,depth/2-wall,-1,HM-3.0)
    cut=[cav]
    # Kabeldurchlaesse zum Brett (7 Schlitze zwischen den Zungen)
    for k in range(-3,4):
        cut.append(box(k*P-5,k*P+5,depth/2-wall-1,depth/2+1,-1,8))
    # OLED-Fenster (links), Platine 27x28 von hinten
    ox,oy = -75, 0
    cut.append(box(ox-11,ox+11,oy-5.6+3,oy+5.6+3,HM-4,HM+1))          # Fenster 22x11,2
    cut.append(box(ox-13.8,ox+13.8,oy-14.2,oy+14.2,HM-3.0-1,HM-1.6))  # Platinenfach
    # Taster 12 mm
    cut.append(M.cylinder(5,6.1,6.1,SEG).translate([-20,0,HM-4]))
    # Netzbuchse 11 mm und USB-Ausschnitt in der Frontwand (Spielerseite)
    cut.append(M.cylinder(5,5.7,5.7,SEG).rotate([90,0,0]).translate([70,-depth/2+1,6.5]))
    cut.append(box(40-6.5,40+6.5,-depth/2-1,-depth/2+wall+1,3,10))
    t = t - sum(cut[1:], cut[0])
    # Eckdomen fuer Deckelschrauben (M3 selbstschneidend)
    for sx in (-1,1):
        for sy in (-1,1):
            x=sx*(W/2-wall-4.5); y=sy*(depth/2-wall-4.5)
            post = M.cylinder(HM-3.0, 3.4,3.4,SEG).translate([x,y,0]) - M.cylinder(9,1.3,1.3,24).translate([x,y,0.0])
            t = t + post
    # Zungen an der Brettseite
    tg = rotz(tongue_E(),90)   # Zunge bei +y = P/2
    for k in range(8):
        t = t + tg.translate([(k-3.5)*P, depth/2-P/2, 0])
    return t

def module_lid(depth=45.0, wall=2.0):
    W = 8*P
    lid = box(-W/2+wall+0.2,W/2-wall-0.2,-depth/2+wall+0.2,depth/2-wall-0.2,0,2.0)
    for sx in (-1,1):
        for sy in (-1,1):
            x=sx*(W/2-wall-4.5); y=sy*(depth/2-wall-4.5)
            lid = lid - M.cylinder(3,1.7,1.7,24).translate([x,y,-0.5])
    return lid

if __name__ == '__main__':
    out = '.'
    tl = tile()
    print('Kachel status:', tl.status(), 'genus', tl.genus())
    save_stl(tl, f'{out}/kachel.stl')
    for name,fn in (('bauer',pawn),('turm',rook),('laeufer',bishop),('dame',queen),('koenig',king),('springer',knight)):
        save_stl(with_magnet(fn()), f'{out}/figur_{name}.stl')
    save_stl(module(), f'{out}/bedienmodul.stl')
    save_stl(module_lid(), f'{out}/bedienmodul_deckel.stl')
    # 2x2-Testfeld (55 x 55 mm) und komplettes Brett 8x8 (220 x 220 mm, genau eine Druckplatte)
    def grid(n):
        ts = [tl.translate([(i-(n-1)/2)*P,(j-(n-1)/2)*P,0]) for i in range(n) for j in range(n)]
        return sum(ts[1:], ts[0])
    save_stl(grid(2), f'{out}/testfeld_2x2.stl')
    brett = grid(8)
    print('Brett 8x8:', [round(v,1) for v in brett.bounding_box()], 'status', brett.status(), 'Volumen cm3', round(brett.volume()/1000,1))
    save_stl(brett, f'{out}/brett_8x8.stl')
    q = grid(4); print('Viertel 4x4:', [round(v,1) for v in q.bounding_box()], round(q.volume()/1000,1),'cm3')
    save_stl(q, f'{out}/brett_viertel_4x4.stl')
