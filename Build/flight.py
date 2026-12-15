"""Verify the default flying pawn and the actual spawn in an isolated PIE world."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

level=ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ed=ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
result=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))/'Plaza'/'flight.json'
result.parent.mkdir(parents=True,exist_ok=True)
s=dict(frame=0,end=False,start=time.monotonic())

def finish(ok, msg):
    ue.log('FLIGHT_CHECK '+str([ok,msg]))
    result.write_text(json.dumps(dict(success=ok,summary=msg),indent=2),encoding='utf8')
    s["end"]=True
    if ed.get_game_world(): level.editor_request_end_play()

def tick(dt):
    if s["end"]:
        if not ed.get_game_world() or time.monotonic()-s["start"]>80:
            ue.unregister_slate_post_tick_callback(s['handle'])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return
    try:
        if time.monotonic()-s["start"]>60: return finish(False,'PIE timeout')
        game=ed.get_game_world()
        if not game: return
        pawn=ue.GameplayStatics.get_player_pawn(game,0)
        if not pawn: return
        here=pawn.get_actor_location()
        frame=s['frame']
        if not frame:
            s['initial']=here.x
            try:
                for a in (ue.SystemLibrary.sphere_overlap_actors(game,here,40.,[ue.ObjectTypeQuery.OBJECT_TYPE_QUERY1],ue.StaticMeshActor,[]) or []):
                    c=a.get_component_by_class(ue.StaticMeshComponent)
                    ue.log('FLIGHT_CONTACT '+str(c.get_editor_property("static_mesh").get_name())+' '+str(c.get_editor_property("static_mesh").get_editor_property("body_setup").get_editor_property("collision_trace_flag")))
            except Exception as e:
                ue.log('FLIGHT_DIAG '+str(e))
            ue.log('FLIGHT_SPAWN '+str(here))
        if frame in (0,1,4,12,30,55,95):
            ue.log('FLIGHT_STATE '+str(frame)+' '+str(here)+' '+str(pawn.get_control_rotation()))
        # Fix the test heading to +X, so the host mouse and editor camera do not drive the run.
        pawn.get_controller().set_control_rotation(ue.Rotator(0.,0.,0.))
        if frame<100 and here.x<s['initial']+410:
            pawn.move_forward(1.)
        elif 'forward' not in s:
            s['forward']=here.x
            s['turn']=frame
            s['floor']=here.z
        elif frame<s['turn']+52 and here.z<s['floor']+94:
            pawn.move_up_world(1.)
        else:
            travel=s['forward']-s['initial']
            rise=here.z-s['floor']
            finish(abs(s["initial"]+1750)<15 and travel>35 and rise>10,
                   dict(pawn=pawn.get_class().get_name(),spawn_x_cm=s["initial"],travel_cm=travel,rise_cm=rise))
        s['frame']+=1
    except Exception:
        finish(False,traceback.format_exc())

level.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
s['handle']=ue.register_slate_post_tick_callback(tick)
