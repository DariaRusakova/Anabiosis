"""Rendered PIE regression: hand IK must initialize without entering the menu.

Run with UnrealEditor -ExecutePythonScript=.../verify_hand_startup.py.
HAND_STARTUP_MAPS optionally supplies a JSON list of maps. No assets are saved.
"""
import json
import os
import time
from pathlib import Path
import unreal

unreal.EditorPythonScripting.set_keep_python_script_alive(True)

maps = json.loads(os.environ.get('HAND_STARTUP_MAPS', 'null')) or [
    '/Game/LevelDesign/ThreeIslands/Build_001/L_ThreeIslands_001',
    '/Game/VisualPolish/L_VisualPolish',
    '/Game/Weapons/Elemental/Build_003/L_ElementalWeapons_003',
    '/Game/FirstPerson/Lvl_FirstPerson',
    '/Game/UI/L_Main_menu',
]
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'HandsStartup'
out.mkdir(parents=True, exist_ok=True)
results = []
index = 0
phase = 'load'
started = time.monotonic()
handle = None
busy = False
prepared_world = None


def tick(delta):
    global index, phase, started, handle, busy, prepared_world
    # Loading a level pumps Slate; prevent nested callbacks from loading it again.
    if busy:
        return
    busy = True
    try:
        if phase == 'load':
            if index == len(maps):
                payload = {'passed': all(r['passed'] for r in results), 'maps': results}
                (out / 'pie-result.json').write_text(json.dumps(payload, indent=2), encoding='utf8')
                unreal.log('HANDS_STARTUP_RESULT ' + ('PASS' if payload['passed'] else 'FAIL'))
                unreal.unregister_slate_post_tick_callback(handle)
                unreal.SystemLibrary.quit_editor()
                return
            assert levels.load_level(maps[index]), maps[index]
            levels.editor_request_begin_play()
            phase, started = 'play', time.monotonic()
        elif phase == 'play':
            world = editor.get_game_world()
            pawn = unreal.GameplayStatics.get_player_character(world, 0) if world else None
            if world and prepared_world != world.get_path_name():
                actual_pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
                unreal.log('HANDS_STARTUP_SPAWN ' + json.dumps({
                    'world': world.get_path_name(),
                    'pawn': actual_pawn.get_class().get_path_name() if actual_pawn else None,
                }))
                if pawn:
                    # Check hand startup independently of combat and floor collision.
                    pawn.set_editor_property('can_be_damaged', False)
                    pawn.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
                    prepared_world = world.get_path_name()
            if not pawn and time.monotonic() - started < 45:
                return
            if time.monotonic() - started < 4:
                return
            checks = {'player_spawned': pawn is not None}
            detail = {}
            if pawn:
                detail['player'] = pawn.get_class().get_path_name()
                meshes = pawn.get_components_by_class(unreal.SkeletalMeshComponent)
                arms = next((m for m in meshes if m.get_name() == 'First Person Mesh'), None)
                anim = arms.get_anim_instance() if arms else None
                components = pawn.get_components_by_class(unreal.SceneComponent)
                root = next((c for c in components if c.get_name() == 'ElementalWeaponRoot'), None)
                menu = maps[index] == '/Game/UI/L_Main_menu'
                if menu:
                    checks['menu_has_no_weapon_root'] = root is None
                    controller = unreal.GameplayStatics.get_player_controller(world, 0)
                    checks['menu_keeps_cursor'] = controller.get_editor_property('show_mouse_cursor')
                else:
                    checks['hand_ik_animation'] = bool(anim and anim.get_class().get_name() == 'ElementalFirstPersonAnimInstance')
                    checks['weapon_root_created'] = root is not None
                if root and arms and not menu:
                    definition = pawn.get_editor_property('weapon_loadout')[0]
                    transform = root.get_world_transform()
                    for side in ['right', 'left']:
                        target = transform.transform_location(definition.get_editor_property(side + '_hand_offset'))
                        actual = arms.get_socket_location('hand_r' if side == 'right' else 'hand_l')
                        error = (actual - target).length()
                        detail[side + '_grip_error_cm'] = error
                        checks[side + '_grip'] = error < 15
            result = {'map': maps[index], 'passed': all(checks.values()), 'checks': checks, **detail}
            results.append(result)
            unreal.log('HANDS_STARTUP ' + json.dumps(result))
            levels.editor_request_end_play()
            phase, started = 'stop', time.monotonic()
        elif phase == 'stop' and not levels.is_in_play_in_editor() and time.monotonic() - started > 1:
            index += 1
            phase = 'load'
    except Exception as error:
        (out / 'pie-error.txt').write_text(str(error), encoding='utf8')
        unreal.log_error('HANDS_STARTUP_ERROR ' + str(error))
        unreal.unregister_slate_post_tick_callback(handle)
        levels.editor_request_end_play()
        unreal.SystemLibrary.quit_editor()
    finally:
        busy = False


handle = unreal.register_slate_post_tick_callback(tick)
