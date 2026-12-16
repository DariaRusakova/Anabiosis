"""Execute in Unreal Editor after Tools/VisualPolish/eclipse.py."""
import unreal as u
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/'Eclipse'
folder='/Game/VisualPolish/Eclipse'
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
M=u.MaterialEditingLibrary
L=u.VisualPolishEditorLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
palette=[
    ((.058,.045,.063),(8,5,10)),((.86,.47,.115),(70,26,4)),((.86,.77,.59),(90,83,64)),
    ((.46,.87,1),(330,1510,2500)),((.29,.025,.018),(58,3,2)),((1,.11,.01),(3100,204,9)),
    ((.032,.075,.17),(5,13,32)),((.42,.17,.049),(34,10,2)),((.04,.34,.43),(5,60,102)),
    ((.012,.013,.024),(2,2,5)),((1,.7,.18),(2550,1150,158))]
def material():
    path=folder+'/M_EclipseInlay'
    if A.does_asset_exist(path):return A.load_asset(path)
    mat=tools.create_asset('M_EclipseInlay',folder,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    assert L.set_property_text(mat,'bUsedWithNanite','True')
    def link(o,k,src):
        assert L.set_property_text(o,k,f"(Expression={src.get_class().get_name()}'{src.get_path_name()}')")
    def node(cls,x,y,**props):
        obj=M.create_material_expression(mat,cls,x,y)
        for k,v in props.items():obj.set_editor_property(k,v)
        return obj
    uv=node(u.MaterialExpressionTextureCoordinate,-920,0)
    slab=node(u.MaterialExpressionSubstrateSlabBSDF,-255,0)
    for i,prop in enumerate(('DiffuseAlbedo','EmissiveColor')):
        code='float id=floor(UV.x*16.);\n'
        # The inlay was authored for EV 9.65. Limit emission on brighter
        # test maps without changing the camera or environment exposure.
        emissive=prop=='EmissiveColor'
        if emissive:
            code='float glowScale = min(1., View.OneOverPreExposure / 800.);\n'+code
        scale='glowScale * ' if emissive else ''
        for j,swatch in enumerate(palette):
            code+=f'if(id<{j+.5}) return {scale}float3{swatch[i]};\n'
        inp=u.CustomInput()
        inp.set_editor_property('input_name','UV')
        expr=node(u.MaterialExpressionCustom,-640,i*200,inputs=[inp],code=code+f'return {scale}float3(0.,0.,0.);',output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        assert M.connect_material_expressions(uv,'',expr,'UV')
        link(slab,prop,expr)
    link(slab,'Roughness',node(u.MaterialExpressionConstant,-440,435,r=.38))
    link(next(o for o in L.subobjects(mat) if o.get_class().get_name()=='MaterialEditorOnlyData'),'FrontMaterial',slab)
    M.recompile_material(mat)
    assert A.save_loaded_asset(mat,False)
    return mat
mat=material()
for file in sorted(root.glob('SM_*.obj')):
    if A.does_asset_exist(folder+'/'+file.stem) and '-RebuildEclipse' not in u.SystemLibrary.get_command_line():continue
    task=u.AssetImportTask()
    for k,v in dict(filename=str(file),destination_path=folder,automated=True,save=False,replace_existing=True).items():
        task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    mesh=next(o for o in task.get_objects() if isinstance(o,u.StaticMesh))
    mesh.set_material(0,mat)
    assert A.save_loaded_asset(mesh,False)
    u.log('ECLIPSE '+mesh.get_name()+' '+str(mesh.get_bounds()))
