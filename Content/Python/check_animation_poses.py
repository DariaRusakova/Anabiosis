"""Read-only check of gameplay and source animation assets via Unreal Python."""
import math
import unreal as u

registry = u.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
options = u.AnimPoseEvaluationOptions()
poses = u.AnimPoseExtensions
errors = set()
total = samples = transforms = 0

for kind in ('AnimSequence', 'AnimMontage', 'AnimComposite', 'BlendSpace', 'AnimBlueprint'):
    cls = u.TopLevelAssetPath('/Script/Engine', kind)
    assets = [a for a in registry.get_assets_by_class(cls, True)
              if str(a.package_name).startswith('/Game/')]
    for asset in assets:
        obj = asset.get_asset()
        skeleton = 'target_skeleton' if kind == 'AnimBlueprint' else 'skeleton'
        if not obj or not obj.get_editor_property(skeleton):
            errors.add(str(asset.package_name))
            continue
        if kind not in ('AnimSequence', 'AnimMontage', 'AnimComposite'):
            continue
        duration = obj.get_play_length()
        if not math.isfinite(duration) or duration <= 0:
            errors.add(str(asset.package_name))
            continue
        if kind != 'AnimSequence':
            continue
        for t in (0, .25, .5, .75, 1):
            pose = poses.get_anim_pose_at_time(obj, t * duration, options)
            bones = poses.get_bone_names(pose)
            samples += 1
            if not bones:
                errors.add(str(asset.package_name))
            for bone in bones:
                transform = poses.get_bone_pose(pose, bone, u.AnimPoseSpaces.WORLD)
                xyz = transform.translation
                q = transform.rotation
                scale = transform.scale3d
                values = (xyz.x, xyz.y, xyz.z, q.x, q.y, q.z, q.w, scale.x, scale.y, scale.z)
                if not all(map(math.isfinite, values)):
                    errors.add(str(asset.package_name))
                transforms += 1
    u.log(f'POSES {kind} {len(assets)}')
    total += len(assets)
u.log(f'POSES checked {total} sampled {samples} transforms {transforms} issues {sorted(errors)}')
assert not errors, sorted(errors)