import unreal as u
assets=u.get_editor_subsystem(u.EditorAssetSubsystem)
for path,expected in [('/Game/Quests/BPC_Reputation',6),('/Game/Enemy/BP_EnemyAI',2),('/Game/Enemy/BP_FlyingCombat',2)]:
    bp=assets.load_asset(path)
    count=u.VisualPolishEditorLibrary.rescale_reputation(bp)
    assert count in [0,expected],(path,count)
    if count:
        u.BlueprintEditorLibrary.compile_blueprint(bp)
        assert assets.save_loaded_asset(bp,False)
        u.log("REPUTATION saved "+str((path,count)))
        continue  # verify the regenerated graphs on a fresh load
    graph=u.VisualPolishEditorLibrary.describe_object(bp)
    if expected==6:assert ' = 1000\n' not in graph
    else:assert '  B = 500\n' not in graph
    u.log('REPUTATION '+str((path,count)))