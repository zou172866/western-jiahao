"""Run with UnrealEditor-Cmd -ExecutePythonScript. Editor-only: runtime uses cooked assets."""
from pathlib import Path
import hashlib
import json
import math
import struct
import traceback
import zlib
import unreal as ue

PROJECT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
ART = PROJECT / "SourceArt"
SAVED = PROJECT / "Saved" / "Plaza"
SAVED.mkdir(parents=True, exist_ok=True)
REPORT = SAVED / "build.json"
ASSET = ue.EditorAssetLibrary
ED = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
LEVEL = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
ME = ue.MaterialEditingLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
ROOT = "/Game/SaintCity"
MAP = ROOT + "/Maps/L_CopperSun"
V = ue.Vector
COLOR = ue.LinearColor
MP = ue.MaterialProperty

def status(state, **extra):
    ue.log("FRONTIER " + state + " " + str(extra)[:240])
    REPORT.write_text(json.dumps(dict(state=state, **extra), indent=2),encoding="utf8")

def optional(target, key, value):
    try:
        target.set_editor_property(key, value)
    except Exception as exc:
        ue.log_warning("Optional %s on %s: %s" % (key, type(target).__name__, exc))

def save(obj):
    if not obj or not ASSET.save_loaded_asset(obj, only_if_is_dirty=False):
        raise RuntimeError("Could not save " + str(obj))

def load_textures(paths):
    dst = ROOT + "/Textures"
    tasks = []
    result = {}
    for key, relative in paths.items():
        name = dst + "/" + key
        if ASSET.does_asset_exist(name):
            result[key] = ASSET.load_asset(name)
            continue
        task = ue.AssetImportTask()
        for prop,val in dict(filename=str(ART / relative), destination_path=dst,
                             destination_name=key, automated=True, save=False,
                             replace_existing=False).items():
            task.set_editor_property(prop, val)
        tasks.append((key,task))
    if tasks:
        TOOLS.import_asset_tasks([t[1] for t in tasks])
    for key,task in tasks:
        imported = list(task.get_objects())
        if len(imported)!=1:
            raise RuntimeError("Texture import failed "+key+" "+str(imported))
        result[key]=imported[0]
    for key,tex in result.items():
        if key.endswith("_N"):
            tex.set_editor_property("compression_settings",ue.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb",False)
            # OpenGL normals from the original project.
            tex.set_editor_property("flip_green_channel",True)
        elif key.endswith("_ORM"):
            tex.set_editor_property("compression_settings",ue.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb",False)
        else:
            tex.set_editor_property("compression_settings",ue.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb",True)
        save(tex)
    return result

def make_material(tag, spec, tex):
    dst = ROOT + "/Materials"
    name = "M_" + tag
    path = dst + "/" + name
    if ASSET.does_asset_exist(path):
        return ASSET.load_asset(path)
    m=TOOLS.create_asset(name, dst, ue.Material, ue.MaterialFactoryNew())
    if not m: raise RuntimeError("Material creation failed "+tag)
    m.set_editor_property("two_sided",spec["two_sided"])
    if spec["masked"]:
        m.set_editor_property("blend_mode",ue.BlendMode.BLEND_MASKED)
        m.set_editor_property("opacity_mask_clip_value",.36)
    def node(cls,x,y,**props):
        obj = ME.create_material_expression(m,getattr(ue,"MaterialExpression"+cls),x,y)
        for k,v in props.items(): obj.set_editor_property(k,v)
        return obj
    def link(a,output,b,input_name):
        if not ME.connect_material_expressions(a,output,b,input_name):
            raise ValueError((tag,output,input_name))
    def put(a, prop, output=""):
        if not ME.connect_material_property(a,output,getattr(MP,"MP_"+prop)):
            raise ValueError((tag,prop,output))
    def sample(key,y,kind):
        sampler = getattr(ue.MaterialSamplerType,"SAMPLERTYPE_"+kind)
        return node("TextureSample",-1110,y,texture=tex[key],sampler_type=sampler)
    def mul(a,b,x,y):
        obj=node("Multiply",x,y)
        link(a,"",obj,"A")
        if isinstance(b,float): obj.set_editor_property("const_b",b)
        else: link(b,"",obj,"B")
        return obj
    def detail(code, x, y, animate=False):
        # The texture coordinates already describe physical metres on each road/wall.
        ports=["Coords"]+(["Seconds","TownPosition"] if animate else [])
        inputs=[]
        for key in ports:
            entry=ue.CustomInput()
            entry.set_editor_property("input_name",key)
            inputs.append(entry)
        result=node("Custom",x,y,code=code,inputs=inputs,
                    output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
        link(node("TextureCoordinate",x-320,y),"",result,"Coords")
        if animate:
            link(node("Time",x-320,y+160),"",result,"Seconds")
            pos=node("WorldPosition",x-350,y+315)
            link(pos,"",result,"TownPosition")
        return result
    base=node("VertexColor",-620,-660)
    if tag=="Trail":
        def blend(name,y,code,items):
            pins=[]
            for attr,obj in items:
                p=ue.CustomInput()
                p.set_editor_property("input_name",attr)
                pins.append(p)
            stage=node("Custom",-440,y,code=code,inputs=pins,
                      output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3,description=name)
            for attr,obj in items: link(obj,"",stage,attr)
            return stage
        def rock(name,y,scale):
            uv=node("TextureCoordinate",-1480,y,u_tiling=scale,v_tiling=scale)
            texels=[]
            for suffix,kind in (("_D","COLOR"),("_N","NORMAL"),("_ORM","MASKS")):
                s=sample("T_"+name+suffix,y+280*len(texels),kind)
                link(uv,"",s,"UVs")
                texels.append(s)
            return texels
        crust=rock("Hardpan",-1850,.272)
        gravel=rock("Scree",-950,.487)
        track=rock("Wagon",0,.079)
        lay=rock("dust",920,.343)
        def inputs(ch):
            return [("Crust",crust[ch]),("Stones",gravel[ch]),("Wheels",track[ch]),("Dust",lay[ch]),("Weights",base)]
        albedo=blend("Dry wash · clay and gravel",-410,"""
float3 wheat=lerp(Dust*float3(1.14,.94,.79),float3(.30,.17,.085),.37);
float strata=saturate(.51*Weights.r+.48*(Crust.g-.21));
float grit=saturate(Weights.g*.61+Stones.g*.41-.09);
float3 soil=lerp(wheat,Crust*float3(1.,.72,.54),strata);
soil=lerp(soil,Stones*float3(1.65,1.42,1.25),grit);
float dusting=clamp(.87+Wheels.r*.81,.71,1.41);
return soil*dusting*clamp(.37+.94*Weights.b,.37,1.28);
""",inputs(0))
        put(albedo,"BASE_COLOR")
        nrm=blend("Soil relief",10,"""
float3 n=lerp(Dust,Crust,Weights.r*.67);
n=lerp(n,Stones,Weights.g*.85);
return normalize(float3(n.xy*.57+Wheels.xy*.17,n.z));
""",inputs(1))
        put(nrm,"NORMAL")
        mask=blend("Cavity and roughness",490,"""
float3 marks=lerp(lerp(Dust,Crust,Weights.r),Stones,Weights.g);
return float3(marks.r*(.81+.19*Wheels.r),clamp(.06+marks.g,.63,.98),0.);
""",inputs(2))
        for channel,prop in [("r","AMBIENT_OCCLUSION"),("g","ROUGHNESS")]:
            msk=node("ComponentMask",-220,510 if channel=="r" else 670,r=channel=="r",g=channel=="g",b=False,a=False)
            link(mask,"",msk,"")
            put(msk,prop)
        ME.recompile_material(m)
        save(m)
        return m
    if spec["color"]:
        albedo=sample(spec["color"],-370,"COLOR")
        if spec["masked"]: put(albedo,"OPACITY_MASK","A")
        if spec["gain"]!=1.:
            albedo=mul(albedo,float(spec["gain"]),-815,-395)
        if spec["bias"]:
            add=node("Add",-615,-335,const_b=float(spec["bias"]))
            link(albedo,"",add,"A")
            albedo=add
        base=mul(base,albedo,-295,-495)
    if tag=="Dirt":
        # Model a pair of wagon wheel impressions bending around the raised compass.
        road=detail("""
float2 p=float2(Coords.x,-Coords.y)/0.29;
float bend=1.0-smoothstep(4.4,18.8,abs(p.y+.49));
float2 lane=float2(p.x-.77-6.3*bend-.46*sin(.24*p.y),p.y+25.6+.058*p.x+.81*sin(.23*p.x));
float jitter=.041*sin(2.68*p.x+3.1*p.y)+.014*cos(8.4*p.x-8.8*p.y);
float2 g=abs(abs(lane+jitter)-float2(.773,.735));
float d=min(g.x,g.y);
float aa=min(.22,fwidth(d));
float track=1.-smoothstep(.025,.105+aa,d);
float rim=(1.-smoothstep(.11,.29+aa,d))-track;
float weather=sin(p.x*.76+sin(p.y*.82))+cos(.33*p.y+.58*p.x);
float wash=.97+.06*weather+.045*cos(p.x*2.74-.4*p.y);
float wear=1.-track*(.31+.1*weather)+.093*rim;
return wash*wear*float3(1.12,1.0,.91);
""",-540,-1070)
        base=mul(base,road,-95,-655)
    if tag in ("Leaf","Sage","Bunting","Swag"):
        weight={"Leaf":"1.-Coords.y","Sage":"1.-frac(Coords.y*2.)",
                "Swag":"saturate(4.34+Coords.y/2.8)","Bunting":"0.68"}[tag]
        amplitude={"Leaf":4.5,"Sage":3.3,"Bunting":8.8,"Swag":4.1}[tag]
        program="""
float w=WEIGHT;
float2 place=TownPosition.xy*.01;
float phase=Seconds*1.63-dot(place,float2(.76,.34));
float gust=.61+.39*sin(.45*phase+.12*place.y);
float wave=gust*(sin(phase)+.24*sin(3.1*phase+Coords.x*4.1));
return float3(.82,.37,.08)*SIZE*w*w*wave;
""".replace("WEIGHT",weight).replace("SIZE",str(amplitude))
        put(detail(program,-585,810,True),"WORLD_POSITION_OFFSET")
    put(base,"BASE_COLOR")
    if spec["normal"]:
        put(sample(spec["normal"],55,"NORMAL"),"NORMAL")
    if spec["orm"]:
        packed=sample(spec["orm"],400,"MASKS")
        put(packed,"AMBIENT_OCCLUSION","R")
        put(packed,"ROUGHNESS","G")
        if spec["metallic"]>0:
            put(packed,"METALLIC","B")
        else:
            put(node("Constant",-245,-125,r=0.0),"METALLIC")
    else:
        for y,prop in enumerate(["roughness","metallic"]):
            put(node("Constant",-280,30+140*y,r=spec[prop]),prop.upper())
    if tag in ("Straw","Leaf","Sage"):
        put(mul(base,.26 if tag=="Leaf" else .43,-110,545),"EMISSIVE_COLOR")
    elif tag=="Windows":
        glass=detail("""
float2 p=float2(Coords.x,-Coords.y)/.29;
float2 section=floor((p+float2(1.42,-.44))/float2(3.25,3.13));
float variation=frac(sin(dot(section,float2(47.51,71.37)))*1437.32);
float y=p.y-3.13*section.y;
float lamp=exp(-1.55*(y-1.97)*(y-1.97))*(.87+.13*sin(3.15*p.x));
float blinds=.90+.10*cos(23.4*p.x+.59*sin(7.*y));
return lerp(float3(.28,.12,.052),float3(.98,.50,.20),lamp)*(.7+.21*variation)*blinds;
""",-475,540)
        put(glass,"EMISSIVE_COLOR")
    elif max(spec["emission"])>0:
        put(node("Constant3Vector",-350,450,constant=COLOR(*spec["emission"],1.0)),"EMISSIVE_COLOR")
    ME.recompile_material(m)
    save(m)
    return m

def unpack_mesh(entry):
    raw=zlib.decompress((ART / entry["file"]).read_bytes())
    if hashlib.sha256(raw).hexdigest()!=entry["sha256"] or len(raw)!=entry["triangles"]*144:
        raise IOError(entry["file"])
    mesh=ue.DynamicMesh()
    for start in range(0,len(raw),144*10000):
        records=list(struct.iter_unpack("<12f",raw[start:start+144*10000]))
        b=ue.GeometryScriptSimpleMeshBuffers()
        b.vertices=[V(*r[0:3]) for r in records]
        b.normals=[V(*r[3:6]) for r in records]
        b.uv0=[ue.Vector2D(*r[6:8]) for r in records]
        b.vertex_colors=[COLOR(*r[8:12]) for r in records]
        b.triangles=[ue.IntVector(i,i+1,i+2) for i in range(0,len(records),3)]
        ue.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh,b)
    if mesh.get_triangle_count()!=entry["triangles"]:
        raise RuntimeError("Triangle count mismatch: "+entry["name"])
    return mesh

def new_mesh(entry,material):
    path=ROOT+"/Geometry/"+entry["folder"]+"/"+entry["name"]
    if ASSET.does_asset_exist(path):
        return ASSET.load_asset(path)
    mesh=unpack_mesh(entry)
    opts=ue.GeometryScriptCreateNewStaticMeshAssetOptions()
    opts.enable_recompute_normals=False
    opts.enable_recompute_tangents=True
    opts.enable_collision=entry["collide"]
    opts.collision_mode=ue.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
    opts.enable_nanite=entry["triangles"]>=10000 and entry["material"] not in ("Sage","Leaf","Straw","Chips")
    asset,outcome=ue.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh,path,opts)
    if not asset:
        raise RuntimeError(path+" "+str(outcome))
    if len(asset.get_editor_property("static_materials"))==0:
        slot=ue.StaticMaterial()
        slot.set_editor_property("material_interface",material)
        slot.set_editor_property("material_slot_name",entry["material"])
        asset.set_editor_property("static_materials",[slot])
    asset.set_material(0,material)
    save(asset)
    return asset

def rotation(eye,target):
    return ue.MathLibrary.find_look_at_rotation(V(*eye),V(*target))

def spawn(cls,name,position,folder,rot=None):
    actor=ACTORS.spawn_actor_from_class(cls,V(*position),rot or ue.Rotator())
    if not actor: raise RuntimeError("Spawn failed "+name)
    actor.set_actor_label(name)
    actor.set_folder_path("Frontier/"+folder)
    actor.set_editor_property("tags",["Frontier17"])
    return actor

def add_horizon():
    # Use the native panorama only above the mesa line. The sunset and light share a direction.
    path='/Game/SaintCity/Materials'
    matname='M_RedMesaDusk'
    library=ue.EditorAssetLibrary
    graph=ue.MaterialEditingLibrary
    assettools=ue.AssetToolsHelpers.get_asset_tools()
    folder=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    texname='/Game/SaintCity/Textures/T_Horizon'
    if not library.does_asset_exist(texname):
        task=ue.AssetImportTask()
        task.filename=str(folder/'SourceArt/Sky/T_Horizon.png')
        task.destination_path='/Game/SaintCity/Textures'
        task.automated=True
        task.save=True
        assettools.import_asset_tasks([task])
    panorama=library.load_asset(texname)
    assert panorama
    if library.does_asset_exist(path+'/'+matname):
        m=library.load_asset(path+'/'+matname)
    else:
        m=assettools.create_asset(matname,path,ue.Material,ue.MaterialFactoryNew())
        m.set_editor_property('two_sided',True)
        m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
        m.set_editor_property('is_sky',True)
        def node(kind,x,y):
            return graph.create_material_expression(m,getattr(ue,'MaterialExpression'+kind),x,y)
        def custom(x,y,ports,typ,code):
            c=node('Custom',x,y)
            names=[]
            for key in ports:
                inp=ue.CustomInput()
                inp.set_editor_property('input_name',key)
                names.append(inp)
            c.set_editor_property('inputs',names)
            c.set_editor_property('output_type',typ)
            c.set_editor_property('code',code)
            for key,pin in ports.items():
                assert graph.connect_material_expressions(pin,'',c,key)
            return c
        ray=node("CameraVectorWS",-1400,-260)
        coords=custom(-1090,-90,dict(Ray=ray),ue.CustomMaterialOutputType.CMOT_FLOAT2,"""
float3 n=normalize(-Ray);
float u=atan2(n.y,n.x)*.159154943+.813;
float v=.443-asin(clamp(n.z,-.9999,.9999))*.31831;
return float2(u,clamp(v,.02,.46));
""")
        t=node("TextureSample",-770,-120)
        t.set_editor_property('texture',panorama)
        assert graph.connect_material_expressions(coords,"",t,"UVs")
        light=custom(-360,-170,dict(Ray=ray,Hue=t),ue.CustomMaterialOutputType.CMOT_FLOAT3,"""
float3 n=normalize(-Ray);
float d=max(.0,dot(n,normalize(float3(.58,.744,.255))));
float height=smoothstep(.025,.318,n.z);
float3 dusk=lerp(float3(2.14,1.17,.735),float3(1.06,.84,1.22),height);
float seam=smoothstep(0.00,.065,abs(frac(atan2(n.y,n.x)*.159154943+.813+.5)-.5));
float3 radiance=lerp(dusk, (.078+Hue*3.26)*float3(1.,.79,.98),.89*height*seam);
float3 scatter=float3(1.,.66,.36)*(.86*pow(d,6.)+1.32*pow(d,47.)+3.1*pow(d,496.));
float disc=smoothstep(.99978,.99986,d);
return radiance+scatter+disc*float3(47.,32.,18.);
""")
        assert graph.connect_material_property(light,'',ue.MaterialProperty.MP_EMISSIVE_COLOR)
        graph.recompile_material(m)
        assert library.save_loaded_asset(m,only_if_is_dirty=False)
    a=ue.get_editor_subsystem(ue.EditorActorSubsystem).spawn_actor_from_class(ue.StaticMeshActor,ue.Vector(),ue.Rotator())
    a.set_actor_label('Sky_RedMesa')
    a.set_folder_path('Frontier/Sky')
    c=a.get_component_by_class(ue.StaticMeshComponent)
    c.set_static_mesh(library.load_asset('/Engine/BasicShapes/Sphere'))
    c.set_material(0,m)
    a.set_actor_enable_collision(False)
    c.set_collision_profile_name("NoCollision")
    c.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
    c.set_cast_shadow(False)
    c.set_editor_property('affect_distance_field_lighting',False)
    c.set_editor_property('visible_in_real_time_sky_captures',False)
    a.set_actor_scale3d(ue.Vector(750.,750.,750.))

def add_environment(scene):
    # A warm western sky, a shadowed foreground and more extinction beyond the walkable street.
    up=(0,0,0)
    sun=spawn(ue.DirectionalLight,"Sun_GoldenHour",[0,0,2500],"Sky",
              rotation(up,[-.58,-.744,-.255]))
    light=sun.get_component_by_class(ue.DirectionalLightComponent)
    light.set_mobility(ue.ComponentMobility.MOVABLE)
    light.set_intensity(47.)
    light.set_light_color(COLOR(1.,.74,.552,1.))
    light.set_editor_property("atmosphere_sun_light", True)
    optional(light,"light_source_angle",1.35)
    optional(light,"volumetric_scattering_intensity",1.2)
    spawn(ue.SkyAtmosphere,"Sky_HighDesert",up,"Sky")
    if hasattr(ue,"VolumetricCloud"):
        cloud=spawn(ue.VolumetricCloud,"Sky_HighClouds",up,"Sky")
        layer=cloud.get_component_by_class(ue.VolumetricCloudComponent)
        optional(layer,"layer_bottom_altitude",2.1)
        optional(layer,"layer_height",3.6)
    # These pools of haze are behind the facades and never sit across the main street.
    if hasattr(ue,"LocalFogVolume"):
        for i,pos in enumerate([(-1650,4140,-310),(1360,4360,-250),(-1380,-4140,-230),
                                (1430,-4400,-190),(-4410,0,-310),(4730,2100,-230),(4500,-2060,-140)]):
            vol=spawn(ue.LocalFogVolume,"Dust_Outer_%02d"%i,pos,"Sky/Outskirts")
            vol.set_actor_scale3d(V(3.1,3.1,3.1))
            fog_part=vol.get_component_by_class(ue.LocalFogVolumeComponent)
            optional(fog_part,"radial_fog_extinction",.42)
            optional(fog_part,"height_fog_extinction",.65)
            optional(fog_part,"height_fog_falloff",1.35)
            optional(fog_part,"fog_albedo",COLOR(.83,.58,.39,1.))
    fog=spawn(ue.ExponentialHeightFog,"Fog_CanyonDust",[0,0,110],"Sky")
    fogc=fog.get_component_by_class(ue.ExponentialHeightFogComponent)
    fogc.set_editor_property("fog_density",.10)
    fogc.set_editor_property("fog_height_falloff",.30)
    fogc.set_editor_property("start_distance",2020.)
    fogc.set_editor_property("fog_cutoff_distance",21000.)
    fogc.set_editor_property("enable_volumetric_fog",True)
    optional(fogc,"volumetric_fog_start_distance",1320.)
    optional(fogc,"volumetric_fog_distance",11000.)
    optional(fogc,"volumetric_fog_extinction_scale",1.09)
    optional(fogc,"fog_inscattering_luminance",COLOR(.58,.302,.184,1.))
    optional(fogc,"directional_inscattering_luminance",COLOR(.93,.47,.22,1.))
    sky=spawn(ue.SkyLight,"Sky_Bounce",[0,0,1800],"Sky")
    skylight=sky.get_component_by_class(ue.SkyLightComponent)
    skylight.set_mobility(ue.ComponentMobility.MOVABLE)
    skylight.set_intensity(2.42)
    skylight.set_editor_property("real_time_capture",True)
    fill=spawn(ue.DirectionalLight,"Fill_OpenSky",[-140,0,1600],"Sky",rotation(up,[1.,.55,-.88]))
    fc=fill.get_component_by_class(ue.DirectionalLightComponent)
    fc.set_mobility(ue.ComponentMobility.MOVABLE)
    fc.set_editor_property("atmosphere_sun_light",False)
    fc.set_cast_shadows(False)
    fc.set_editor_property("volumetric_scattering_intensity",0.)
    fc.set_intensity(6.72)
    fc.set_light_color(COLOR(.57,.77,1.,1.))
    add_horizon()
    pp=spawn(ue.PostProcessVolume,"Look_Dusk",up,"Sky")
    pp.set_editor_property("unbound",True)
    settings=pp.get_editor_property("settings")
    for key,value in [("auto_exposure_min_brightness",1.70),("auto_exposure_max_brightness",2.44),
                      ("auto_exposure_bias",.36),("bloom_intensity",.34),("vignette_intensity",.27)]:
        optional(settings,"override_"+key,True)
        optional(settings,key,value)
    pp.set_editor_property("settings",settings)
    for i,l in enumerate(scene["lights"]):
        a=spawn(ue.PointLight,"Lantern_%02d"%(i+1),l["position"],"Lights")
        c=a.get_component_by_class(ue.PointLightComponent)
        c.set_mobility(ue.ComponentMobility.MOVABLE)
        c.set_editor_property("intensity_units",ue.LightUnits.LUMENS)
        c.set_intensity(l["energy"]*117.)
        c.set_light_color(COLOR(*[float(v)**2.2 for v in l["color"]],1.))
        c.set_attenuation_radius(l["radius"])
        c.set_editor_property("source_radius",4.)
        c.set_cast_shadows(i in (0,1,2))
    for name,view in scene["views"].items():
        cam=spawn(ue.CameraActor,"CAM_"+name,view["eye"],"Cameras",rotation(view["eye"],view["target"]))
        c=cam.get_component_by_class(ue.CameraComponent)
        c.set_field_of_view(view["fov"])
        c.set_aspect_ratio(16./9.)
    spawn(ue.PlayerStart,"PlayerStart_Street",scene["spawn"],"Visit")
    view=scene["views"]["Compass"]
    ED.set_level_viewport_camera_info(V(*view["eye"]),rotation(view["eye"],view["target"]))


def build():
    spec=json.loads((ART/"plaza.json").read_text(encoding="utf8"))
    if spec["version"]!=1 or spec["unit"]!="cm": raise ValueError("Unsupported bundle")
    status("loading",engine=ue.SystemLibrary.get_engine_version())
    # Keep previously saved work intact. Never delete or clear a level for a retry.
    map_path=MAP
    suffix=1
    while ASSET.does_asset_exist(map_path):
        suffix+=1
        map_path=MAP+"_%02d"%suffix
    if not LEVEL.new_level(map_path):
        raise RuntimeError("Could not create "+map_path)
    textures=load_textures(spec["textures"])
    status("materials",textures=len(textures))
    materials={k:make_material(k,v,textures) for k,v in spec["materials"].items()}
    for i,part in enumerate(spec["meshes"]):
        if i%10==0: status("geometry",mesh=i,total=len(spec["meshes"]))
        m=materials[part["material"]]
        asset=new_mesh(part,m)
        a=spawn(ue.StaticMeshActor,part["name"],part["pivot"],"District/"+part["folder"])
        comp=a.get_component_by_class(ue.StaticMeshComponent)
        comp.set_static_mesh(asset)
        comp.set_material(0,m)
        if not part["collide"]:
            a.set_actor_enable_collision(False)
            comp.set_collision_profile_name("NoCollision")
            comp.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
    status("lighting",meshes=len(spec["meshes"]))
    add_environment(spec)
    ACTORS.set_selected_level_actors([])
    if not LEVEL.save_current_level(): raise RuntimeError("Could not save "+map_path)
    # Read the saved level back through the editor before marking the build ready.
    if not LEVEL.load_level(map_path): raise RuntimeError("Could not reopen "+map_path)
    labels={a.get_actor_label() for a in ACTORS.get_all_level_actors()}
    required=set(p["name"] for p in spec["meshes"]) | {"CAM_"+v for v in spec["views"]}
    required.update({"PlayerStart_Street","Fog_CanyonDust","Sun_GoldenHour","Sky_Bounce","Look_Dusk","Fill_OpenSky","Sky_RedMesa"})
    required.update({"Lantern_%02d"%(i+1) for i in range(len(spec["lights"]))})
    missing=required-labels
    if missing: raise RuntimeError("Missing after reload: "+str(sorted(missing)))
    status("ready", level=map_path, engine=ue.SystemLibrary.get_engine_version(),
           actors=len(labels), meshes=len(spec["meshes"]),lights=len(spec["lights"]),
           materials=len(materials)+1,textures=len(textures)+1,cameras=len(spec["views"]),
           triangles=sum(x["triangles"] for x in spec["meshes"]))

try:
    build()
except Exception:
    status("failed", error=traceback.format_exc())
    ue.log_error(traceback.format_exc())
    raise
