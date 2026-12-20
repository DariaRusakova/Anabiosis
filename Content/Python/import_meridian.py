"""Run after Tools/VisualPolish/meridian.py, before install_meridian.py."""
import unreal as u
from pathlib import Path
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
M=u.MaterialEditingLibrary
L=u.VisualPolishEditorLibrary
folder='/Game/VisualPolish/Meridian'
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/'Meridian'
tools=u.AssetToolsHelpers.get_asset_tools()
inlay=A.load_asset('/Game/VisualPolish/Eclipse/M_EclipseInlay')
assert inlay
def save(asset):
    assert A.save_loaded_asset(asset,False),asset.get_name()

def masonry(name,base,metal,glow):
    path=folder+'/M_'+name
    fresh=not A.does_asset_exist(path)
    mat=A.duplicate_asset(inlay.get_path_name(),path) if fresh else A.load_asset(path)
    assert L.set_property_text(mat,'bUsedWithInstancedStaticMeshes','True')
    nodes=[o for o in L.subobjects(mat) if isinstance(o,u.MaterialExpressionCustom)]
    assert len(nodes)==2
    for node in nodes:
        emit='OneOverPreExposure' in node.get_editor_property('code')
        if fresh and not emit:
            param=u.CustomInput()
            param.set_editor_property('input_name','Pos')
            pins=list(node.get_editor_property('inputs'))
            node.set_editor_property('inputs',pins+[param])
            world=M.create_material_expression(mat,u.MaterialExpressionWorldPosition,-900,340)
            assert M.connect_material_expressions(world,'',node,'Pos')
        code=f'float id=floor(UV.x*16.);float3 tint=float3{base};float3 gild=float3{metal};float3 rune=float3{glow};\n'
        if emit:
            code+="""
float3 c=id>14.5?rune*1.25:(id<1.5 && id>.5?gild*.17:
    (id>6.5 && id<7.5?gild*.058:tint*.055));
return c*min(810.,View.OneOverPreExposure);
"""
        else:
            code+="""
float3 p=Pos*.029;
float3 f=floor(p);
float fleck=frac(52.982*frac(dot(f,float3(.06711,.00584,.013))));
float strata=sin(p.z*.47+sin(p.x*.43)+cos(p.y*.54));
float tone=.90+floor(3.*strata)*.025+fleck*.10;
if(id<.5)return tint*.25;
if(id<1.5)return gild;
if(id<8.)return gild*.45;
if(id>14.5)return rune;
return tint*tone*(id<11.5?1.:(id<12.5?1.15:(id<13.5?.54:1.4)));
"""
        node.set_editor_property('code',code)
    next(o for o in L.subobjects(mat) if isinstance(o,u.MaterialExpressionConstant)).set_editor_property('r',.76)
    M.recompile_material(mat)
    save(mat)
    return mat

base=masonry('Atrium',(.235,.164,.154),(.86,.45,.14),(1.,.43,.07))
masonry('Choir',(.56,.49,.39),(.82,.48,.145),(.19,.78,1.))
masonry('Caldera',(.115,.064,.087),(.62,.185,.044),(1.,.092,.009))
for file in sorted(root.glob('SM_*.obj')):
    path=folder+'/'+file.stem
    if A.does_asset_exist(path) and '-RebuildMeridian' not in u.SystemLibrary.get_command_line():continue
    task=u.AssetImportTask()
    for k,v in dict(filename=str(file),destination_path=folder,automated=True,save=False,replace_existing=True).items():
        task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    mesh=next(o for o in task.get_objects() if isinstance(o,u.StaticMesh))
    mesh.set_material(0,inlay if file.stem[3:] in ['Oracle','Codex','Ring','QuillWing'] else base)
    save(mesh)
    u.log('MERIDIAN mesh '+mesh.get_name()+' '+str(mesh.get_bounding_box()))
u.log('MERIDIAN import complete')
