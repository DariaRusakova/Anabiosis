import unreal
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
bp=unreal.load_asset('/Game/UI/Main_menu')
changed=unreal.VisualPolishEditorLibrary.redirect_level_pins(bp,'L_ThreeIslands_001','/Game/VisualPolish/L_VisualPolish')
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.ElementalWeaponEditorLibrary.is_blueprint_compiled(bp)
if changed:assert A.save_loaded_asset(bp,False)
unreal.log('VP_MENU_REDIRECT '+str(changed))
