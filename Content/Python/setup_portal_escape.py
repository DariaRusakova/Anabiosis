"""Place the escape encounter in the existing Visual Polish level."""
from pathlib import Path
import datetime
import math
import shutil
import struct
import wave
import unreal

V = unreal.Vector
root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
backup = root / "Saved" / "PortalEscape" / datetime.datetime.now().strftime("%Y%m%d-%H%M%S-%f")
backup.mkdir(parents=True)
shutil.copy2(root / "Content/Maps/L_VisualPolish.umap", backup)
built_data = root / "Content/Maps/L_VisualPolish_BuiltData.uasset"
if built_data.exists():
    shutil.copy2(built_data, backup)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_VisualPolish")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
owner_tag = unreal.Name("PortalEscapePlacement")
for actor in actors.get_all_level_actors():
    if owner_tag in actor.tags:
        actors.destroy_actor(actor)

def place(cls, label, point, tags=()):
    actor = actors.spawn_actor_from_class(cls, point)
    assert actor, label
    actor.set_actor_label(label)
    actor.set_actor_location(point, False, True)
    actor.tags = [owner_tag, *map(unreal.Name, tags)]
    return actor

def floor(x, y, height):
    hit = unreal.SystemLibrary.line_trace_single(
        world, V(x, y, 750), V(x, y, -250),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [],
        unreal.DrawDebugTrace.NONE, True)
    assert hit, f"No floor at {x}, {y}"
    blocking, _, _, _, _, impact, *_ = hit.to_tuple()
    assert blocking, f"No blocking floor at {x}, {y}"
    return V(x, y, impact.z + height)

def enemy(suffix):
    name = "BP_Enemy" + suffix
    result = unreal.load_class(None, f"/Game/VisualPolish/{name}.{name}_C")
    assert result, name
    return result

angel = enemy("AngelNormal")
flying = enemy("AngelFlying")
demon = enemy("DemonNormal")
fast = enemy("DemonFast")

level_actors = list(unreal.ActorIterator(world))
runes = [a for a in level_actors if a.get_actor_label().startswith("VP_Base_PortalRune")]
unreal.log(f"Portal placement in {world.get_path_name()}: {len(level_actors)} actors, {len(runes)} ring ornaments")
assert world.get_name() == "L_VisualPolish" and runes, "Base_PortalRune decorations are missing"
locations = [rune.get_actor_location() for rune in runes]
center = V(*(sum(getattr(point, axis) for point in locations) / len(locations) for axis in "xyz"))
portal = place(unreal.PortalObjective, "Escape_Portal", center)
surface = portal.get_editor_property("surface")
surface.set_material(0, unreal.load_asset("/Game/VisualPolish/M_HolySparks"))
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
sound_path = "/Game/PortalEscape/S_PortalOpens"
if not assets.does_asset_exist(sound_path):
    wav = backup / "S_PortalOpens.wav"
    rate = 24000
    with wave.open(str(wav), "wb") as audio:
        audio.setparams((1, 2, rate, 0, "NONE", ""))
        frames = bytearray()
        for sample in range(rate * 2):
            time = sample / rate
            envelope = min(time / .3, 1) * max(0, 1 - time / 2) ** 2
            chord = sum(math.sin(math.tau * frequency * time) for frequency in (110, 164.81, 220, 329.63))
            frames.extend(struct.pack("<h", round(4300 * envelope * chord)))
        audio.writeframes(frames)
    task = unreal.AssetImportTask()
    task.filename = str(wav)
    task.destination_path = "/Game/PortalEscape"
    task.automated = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
sound = assets.load_asset(sound_path)
assert sound, sound_path
portal.set_editor_property("open_sound", sound)

for index, offset in enumerate(portal.get_editor_property("socket_offsets")):
    socket = place(unreal.StaticMeshActor, f"Escape_Socket_{index + 1}", center + offset)
    mesh = socket.static_mesh_component
    mesh.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    mesh.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    socket.set_actor_scale3d(V(.42, .36, .12))

fragments = []
for key, name, x, y, guards, material, yaw in (
    ("Light", "Свет", -8500, 1750, [angel, flying, angel], "M_HolySparks", 0),
    ("Ash", "Пепел", 8500, 1750, [demon, fast, demon], "M_Embers", 180),
    ("Rift", "Разлом", 1650, 1780, [demon, demon, fast], "M_Flame", -90),
):
    position = floor(x, y, 105)
    fragment = place(unreal.PortalFragment, "Escape_Fragment_" + key, position)
    fragment.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    fragment.set_editor_property("fragment_id", unreal.Name(key))
    fragment.set_editor_property("display_name", unreal.Text(name))
    fragment.set_editor_property("guard_classes", guards)
    transform = fragment.get_actor_transform()
    fragment.set_editor_property("guard_offsets", [
        unreal.MathLibrary.inverse_transform_location(transform, floor(x - 285, y + 240, 106)),
        unreal.MathLibrary.inverse_transform_location(transform, floor(x + 285, y + 240, 106)),
        unreal.MathLibrary.inverse_transform_location(transform, floor(x, y - 280, 106)),
    ])
    fragment.get_editor_property("mesh").set_material(0, unreal.load_asset("/Game/VisualPolish/" + material))
    fragments.append(fragment)
portal.set_editor_property("fragments", fragments)

points = []
for side, locations in {
    "West": [(-1500, 550), (-1400, 920), (-1150, 1450)],
    "East": [(1500, 550), (1400, 920), (1150, 1450)],
    "South": [(-700, -1460), (700, -1460), (0, -1770)],
}.items():
    for index, (x, y) in enumerate(locations):
        points.append(place(unreal.TargetPoint, f"Escape_Raid_{side}_{index}", floor(x, y, 108), [side]))

def group(cls, count, delay, side):
    value = unreal.PortalEnemyGroup()
    value.set_editor_property("enemy_class", cls)
    value.set_editor_property("count", count)
    value.set_editor_property("delay_seconds", delay)
    value.set_editor_property("spawn_group", unreal.Name(side))
    return value

raids = []
for groups in (
    [group(demon, 3, 0, "East"), group(fast, 2, 4, "South")],
    [group(angel, 3, 0, "West"), group(flying, 2, 4, "West"), group(fast, 2, 4, "East")],
    [group(demon, 3, 0, "East"), group(angel, 3, 0, "West"), group(flying, 2, 4, "West"), group(fast, 1, 4, "South")],
):
    raid = unreal.PortalRaid()
    raid.set_editor_property("warning_seconds", 3.0)
    raid.set_editor_property("groups", groups)
    raids.append(raid)
component = portal.get_editor_property("raid")
component.set_editor_property("spawn_points", points)
component.set_editor_property("raids", raids)
assert levels.save_current_level()
unreal.log(f"PORTAL_ESCAPE_PLACEMENT PASS {len(fragments)} fragments, {len(points)} spawn points. Backup {backup}")
