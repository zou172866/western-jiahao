"""Unreal Editor viewport review. Run only after Launch.ps1 -Mode Build succeeds."""
from pathlib import Path
import json
import os
import time
import traceback
import unreal as ue

root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved=root/'Saved'/'Plaza'
record=saved/'build.json'
report=json.loads(record.read_text(encoding='utf8')) if record.exists() else dict(level='/Game/SaintCity/Maps/L_CopperSun')
level=ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert level.load_level(report['level'])
ed=ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
actors=ue.get_editor_subsystem(ue.EditorActorSubsystem)
cams={a.get_actor_label()[4:]:a for a in actors.get_all_level_actors() if a.get_actor_label().startswith('CAM_')}
assert len(cams)==22
spec=json.loads((root/'SourceArt/plaza.json').read_text('utf-8'))
lookup={a.get_actor_label():a for a in actors.get_all_level_actors()}
library=ue.EditorAssetLibrary
for part in spec["meshes"]:
    mesh=lookup[part['name']].get_component_by_class(ue.StaticMeshComponent)
    assert mesh.get_editor_property('static_mesh').get_name()==part['name']
    assert mesh.get_material(0).get_name()=='M_'+part['material']
for name in ['PlayerStart_Street','Sun_GoldenHour','Fill_OpenSky','Sky_RedMesa','Fog_CanyonDust','Look_Dusk']:
    assert name in lookup,name
for name in list(spec['textures'])+['T_Horizon']:
    assert library.does_asset_exist('/Game/SaintCity/Textures/'+name),name
assert sum(k.startswith('Lantern_') for k in lookup)==len(spec['lights'])
assert sum(k.startswith('Dust_Outer_') for k in lookup)==7
report.update(state='ready',actors=len(lookup),meshes=len(spec['meshes']),materials=len(spec['materials'])+1,
    textures=len(spec['textures'])+1,cameras=len(cams),lights=len(spec['lights']),
    triangles=sum(x["triangles"] for x in spec["meshes"]),engine=ue.SystemLibrary.get_engine_version())
record.parent.mkdir(parents=True,exist_ok=True)
record.write_text(json.dumps(report,indent=2),encoding='utf8')
ue.log('FRONTIER_RELOAD '+str(report))
selection=os.environ.get('FRONTIER_SHOTS','Stores,Livery,Compass,Coach,Plaza,Crossing,Overview,Inn,Express,Saddler,Ribbon,Rear,Street,Sunset,Front,Saloon,Stoep,Freight,Ticket,Bank,East,West').split(',')
assert all(shot in cams for shot in selection)
folder=saved/'Screens'/time.strftime('%Y%m%d_%H%M%S')
folder.mkdir(parents=True,exist_ok=True)
actors.set_selected_level_actors([])
ue.SystemLibrary.execute_console_command(ed.get_editor_world(),'r.ScreenPercentage 100')
state={'tick':0,'start':time.monotonic(),'file':None,'success':[]}

def finish(error=None):
    ue.unregister_slate_post_tick_callback(state['handle'])
    log=dict(folder=str(folder),frames=state['success'],error=error)
    (saved/'capture.json').write_text(json.dumps(log,indent=2),encoding='utf8')
    if error: ue.log_error(error)
    ue.EditorPythonScripting.set_keep_python_script_alive(False)

def tick(delta):
    try:
        if time.monotonic()-state['start'] > 480:
            finish('Capture timed out')
            return
        if state['file'] is not None:
            f=state['file']
            if f.exists() and f.stat().st_size>32768:
                state['success'].append(f.name)
                selection.pop(0)
                state.update(file=None,tick=0)
                if not selection:
                    finish()
                return
        else:
            cam=cams[selection[0]]
            if state['tick']==0:
                ed.set_level_viewport_camera_info(cam.get_actor_location(),cam.get_actor_rotation())
            state['tick']+=1
            if state['tick']>=100:
                state['file']=folder/(selection[0]+'.png')
                state['task']=ue.AutomationLibrary.take_high_res_screenshot(
                    1920,1080,state['file'].as_posix(),camera=cam,delay=1.0,force_game_view=True)
    except Exception:
        finish(traceback.format_exc())

ue.EditorPythonScripting.set_keep_python_script_alive(True)
state['handle']=ue.register_slate_post_tick_callback(tick)
