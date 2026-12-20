import unreal,runpy
from pathlib import Path
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
for n in ['M_Flame','M_Embers','M_HolySparks']:
 m=unreal.load_asset('/Game/VisualPolish/'+n)
 m.set_editor_property('used_with_static_lighting',True)
 A.save_loaded_asset(m,False)
P=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
runpy.run_path(str(P/'Content/Python/verify_visual_polish.py'),run_name='__main__')
runpy.run_path(str(P/'Content/Python/connect_polish_menu.py'),run_name='__main__')
