"""L_Sercu cilasi: gecici bloklarin ustune kaya ve iskele tahtasi, L04 dogru koluna yesil isikli samandira.

Editorde L_Sercu acikken calistirilir (Tools > Execute Python Script). Tekrar calistirilabilir: once kendi eklediklerini
(etiket 'hedef') siler. Baska hicbir aktoru silmez; bloklari yalniz oyunda gizler, carpismalari kalir. Haritayi kaydetmez.
"""
import unreal, math, random
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem); V=unreal.Vector; R=lambda y,p=0,r=0: unreal.Rotator(r,p,y)
W=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); random.seed(4)
for a in E.get_all_level_actors():
    if a.actor_has_tag('hedef'): E.destroy_actor(a)
H={a.get_actor_label():a for a in E.get_all_level_actors()}
C='/Game/CtrlDrift/Art/Meshes/Cevre/'; say={}
def koy(ad,mesh,yer,yaw=0,olcek=(1,1,1),carpis=False,bagla=None,pitch=0,roll=0):
    a=E.spawn_actor_from_class(unreal.StaticMeshActor,V(*yer),R(yaw,pitch,roll)); c=a.static_mesh_component
    if bagla: c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_static_mesh(unreal.load_asset(mesh if mesh.startswith('/') else C+mesh)); a.set_actor_scale3d(V(*olcek)); c.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS if carpis else unreal.CollisionEnabled.NO_COLLISION)
    say[ad]=say.get(ad,0)+1; a.set_actor_label(f'S01_{ad}_{say[ad]}'); a.set_folder_path('S01/Hedef'); a.tags=['hedef']
    if bagla: a.attach_to_actor(bagla,'',unreal.AttachmentRule.KEEP_WORLD,unreal.AttachmentRule.KEEP_WORLD,unreal.AttachmentRule.KEEP_WORLD,False)
    return a
def gizle(ad): H[ad].set_editor_property('hidden',True)

# 0) L02 iskelesinin arkasinda ucurum modelinin disari cikan iri ucgenlerini orten kaya
koy('Kaya_Ortu_L02','SM_Kaya_Orta',(5400,-18330,60),200,(1.45,1.1,2.1),True)

# 1) fenerin arkasindaki gecici beyaz kutular ve havadaki kup
for ad in ('Cube','Cube2','Cube3','Cube4','Cube5'): gizle(ad)

# 2) izgara desenli bloklar: carpismasi kalir, gorunen kaya olur
def kaya_sirasi(ad,adim=520,en=.78,boy=1.15,yuk=1.0,z=-70):
    a=H[ad]; o,e=a.get_actor_bounds(False); gizle(ad); uzunX=e.x>=e.y; L=(e.x if uzunX else e.y)*2; n=max(1,round(L/adim)); g=(e.y if uzunX else e.x)*2/427
    for i in range(n):
        t=-L/2+(i+.5)*L/n; p=(o.x+t,o.y) if uzunX else (o.x,o.y+t); yaw=(0 if uzunX else 90)+(180 if random.random()<.5 else 0)+random.uniform(-7,7)
        koy('Kaya_Kiyi','SM_Kaya_Orta',(p[0],p[1],z+random.uniform(-35,30)),yaw,(boy*random.uniform(.92,1.08),max(g,.55)*1.25*random.uniform(.92,1.1),yuk*random.uniform(.85,1.15)))
for ad in ('L02_Havuz_Sag0','L02_Havuz_Sol','L02_Havuz_Sag','L02_Kol_Guney'): kaya_sirasi(ad)
gizle('L02_Ada'); o,e=H['L02_Ada'].get_actor_bounds(False)
for x,y,yaw,s,z in ((-600,-120,10,1.05,-60),(-560,150,185,.95,-95),(0,-130,176,1.15,-35),(40,140,-8,1.1,-70),(610,-110,5,1.0,-85),(580,150,172,1.05,-55),(300,10,90,.95,-20),(-300,0,-85,.9,-40)):
    koy('Kaya_Ada','SM_Kaya_Orta',(o.x+x,o.y+y,z),yaw,(s,s*.85,s))
for ad,z in (('L01_Kaya_A',-150),('L01_Kaya_B',-40)):
    a=H[ad]; gizle(ad); l=a.get_actor_location(); koy('Kaya_Tas','SM_Kaya_Orta',(l.x,l.y,z),a.get_actor_rotation().yaw,(.98,1.15,1.25))

# 3) kup iskeleler: tasiyan govde ayni, ustune gercek iskele tahtalari
def iskele(ad,mesh,mx,my):
    a=H[ad]; b=[c for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.get_name()=='Body'][0]; o,e=a.get_actor_bounds(False); l=b.get_world_location(); s=b.get_world_scale()
    b.set_editor_property('visible',False); X,Y,Z=s.x*100,s.y*100,s.z*100; nx,ny=max(1,round(X/mx)),max(1,round(Y/my))
    for i in range(nx):
        for j in range(ny):
            koy('Iskele_Tahta',mesh,(l.x-X/2+(i+.5)*X/nx,l.y-Y/2+(j+.5)*Y/ny,l.z+Z/2-1),180*((i+j)%2),(X/nx/mx,Y/ny/my,1),bagla=a)
for ad in ('L02_Iskele','FloatingDock_L03','FloatingDock_L04'): iskele(ad,'SM_Iskele_Zemin',200,200)
iskele('L02_Iskele2','SM_Iskele_Uzun',599,208)
tahta=unreal.load_asset('/Game/CtrlDrift/Art/Materials/Cevre/MI_Cev_Tahta')
for c in H['L02_SuCarki'].get_components_by_class(unreal.StaticMeshComponent):
    for i in range(c.get_num_materials()): c.set_material(i,tahta)

# 4) L04: dogru kolun iki yaninda yesil isikli samandiralar; isik fenere dogru kosar
yol=[(54100,-18600),(54700,-18250),(56500,-18000),(58500,-18200),(60000,-18500),(63000,-17600),(63900,-16950)]
def nokta(d):
    for (ax,ay),(bx,by) in zip(yol,yol[1:]):
        L=math.hypot(bx-ax,by-ay)
        if d<=L: return ax+(bx-ax)*d/L,ay+(by-ay)*d/L,math.atan2(by-ay,bx-ax)
        d-=L
top=sum(math.hypot(b[0]-a[0],b[1]-a[1]) for a,b in zip(yol,yol[1:])); n=9
BS=unreal.EditorAssetLibrary; sinif=unreal.load_class(None,'/Script/NAVRASJAM.LightBuoy')
for k in range(n):
    x,y,t=nokta(top*k/(n-1)*.999)
    for yan in (-1,1):
        for uz in (950,880,1030,810,740,680):
            px,py=x-math.sin(t)*uz*yan,y+math.cos(t)*uz*yan
            h=unreal.SystemLibrary.sphere_trace_single(W,V(px,py,400),V(px,py,-60),110,unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,[],unreal.DrawDebugTrace.NONE,True)
            if h is None or not h.to_tuple()[0]: break
        else: print('yer yok',k,yan); continue
        a=E.spawn_actor_from_class(sinif,V(px,py,299),R(random.uniform(0,360))); say['Isikli_Samandira']=say.get('Isikli_Samandira',0)+1
        a.set_actor_label(f"S01_Isikli_Samandira_{say['Isikli_Samandira']}"); a.set_folder_path('S01/Hedef'); a.tags=['hedef']; a.set_editor_property('order',k)
        print('samandira',k,yan,round(px),round(py),uz)
H['RaftGate_L04'].set_editor_property('route_text','Işık yok. Köpüğü ve yeşil şamandıraları izle')
print('eklenen',say,'L04 yazisi:',H['RaftGate_L04'].get_editor_property('route_text'))
