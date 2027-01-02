"""Fit one Blender mesh to the surface of a second mesh, with uniform scale.

Object Mode: select the replacement first, then Shift-select the original.
Open this file in Blender's Text Editor and run it (Alt-P). The original
stays put. Only the replacement's object transform is written. As usual,
its children follow it. Use Ctrl-Z in the 3D Viewport to undo.

For two mostly complete static versions of the same scan. The surfaces
may differ in topology, origin, units and orientation. Includes evaluated
modifiers. For ambiguous symmetries, start facing roughly the same way.
No pip packages, geometry edits, file writes or permanent installation.
"""

import itertools
import math

import bpy
import numpy as np
from mathutils import Matrix
from mathutils.bvhtree import BVHTree


def surface(obj, depsgraph):
    """Return world-space surface moments and normalized triangle data."""
    evaluated = obj.evaluated_get(depsgraph)
    matrix = np.array(evaluated.matrix_world)
    mesh = evaluated.to_mesh()
    try:
        mesh.calc_loop_triangles()
        vertices = np.empty((len(mesh.vertices), 3), dtype=np.float32)
        faces = np.empty((len(mesh.loop_triangles), 3), dtype=np.int32)
        mesh.vertices.foreach_get('co', vertices.ravel())
        mesh.loop_triangles.foreach_get('vertices', faces.ravel())
    finally:
        evaluated.to_mesh_clear()

    verts = vertices @ matrix[:3, :3].T
    a, b, c = verts[faces].transpose(1, 0, 2)
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    if not np.isfinite(area.sum()) or area.sum() <= 0:
        raise ValueError(f'{obj.name} needs nonzero surface area.')
    weights = area / area.sum()
    center = ((a + b + c) * weights[:, None]).sum(axis=0) / 3
    verts -= center
    # The three edge midpoints integrate quadratic moments exactly.
    cov = np.zeros((3, 3))
    for u, v in ((a, b), (b, c), (c, a)):
        mid = (u + v) * 0.5 - center
        cov += mid.T @ (mid * weights[:, None]) / 3
    eigenvalues, axes = np.linalg.eigh(cov)
    radius = math.sqrt(eigenvalues.sum())
    if not radius or eigenvalues[1] < 1e-10 * eigenvalues[2]:
        raise ValueError(f'{obj.name} has too little usable geometry.')
    valid = area > 0
    return center + matrix[:3, 3], radius, axes, verts / radius, faces[valid], weights[valid]


def sample(verts, faces, weights, count):
    # Sampling by area avoids overweighting high-detail or dense regions.
    rng = np.random.default_rng(1457)
    triangles = verts[faces[rng.choice(len(faces), count, p=weights)]]
    uv = rng.random((count, 2))
    flip = uv.sum(axis=1) > 1.0
    uv[flip] = 1.0 - uv[flip]
    a, b, c = triangles.transpose(1, 0, 2)
    return a + (b - a) * uv[:, :1] + (c - a) * uv[:, 1:]


def starting_rotations(src_axes, dst_axes):
    yield np.eye(3)  # The two objects may already face the same way.
    for order in itertools.permutations(range(3)):
        for signs in itertools.product((-1, 1), repeat=3):
            rot = (dst_axes[:, order] * signs) @ src_axes.T
            if np.linalg.det(rot) > 0:
                yield rot


def rotation_vector(w):
    angle = np.linalg.norm(w)
    if angle < 1e-12:
        return np.eye(3)
    x, y, z = w / angle
    skew = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + np.sin(angle) * skew + (1 - np.cos(angle)) * (skew @ skew)


def nearest(tree, p):
    hits = [tree.find_nearest(x) for x in p.tolist()]
    q, normals, _, d = zip(*hits)
    if None in d:
        raise ValueError('Could not find a nearby surface.')
    return np.array(q), np.array(normals), np.array(d)


def score(tree, points, fit):
    linear, shift = fit
    _, _, distances = nearest(tree, points @ linear.T + shift)
    keep = int(0.9 * len(points))
    return np.partition(distances, keep)[:keep].mean()


def refine(tree, points, fit, iterations):
    """Robust point-to-plane ICP. Solve jointly for rotation, offset and scale."""
    linear, shift = fit
    for _ in range(iterations):
        p = points @ linear.T + shift
        q, normals, d = nearest(tree, p)
        cutoff = max(2.5 * np.median(d), 1e-6)
        weights = 1 / np.sqrt(1 + (d / cutoff)**2)
        weights[d > np.quantile(d, 0.93)] = 0
        normal_depth = (p * normals).sum(axis=1)
        jac = np.column_stack((np.cross(p, normals), normals, normal_depth))
        rhs = ((q - p) * normals).sum(axis=1)
        step = np.linalg.lstsq(jac * weights[:, None], rhs * weights, rcond=1e-5)[0]
        if not np.isfinite(step).all():
            raise ValueError('Unstable registration. Check the two meshes.')
        if np.linalg.norm(step) < 2e-7:
            break
        step /= max(1, np.linalg.norm(step[:3]) / 0.25,
                    np.linalg.norm(step[3:6]) / 0.25, abs(step[6]) / 0.1)
        update = rotation_vector(step[:3]) * (1 + step[6])
        if not 0.65 < np.linalg.det(update @ linear)**(1/3) < 1.5:
            break
        linear, shift = update @ linear, update @ shift + step[3:6]
    return linear, shift


def register_surfaces(moving, reference, depsgraph):
    cs, rs, us, vs, fs, ws = surface(moving, depsgraph)
    points = sample(vs, fs, ws, 5600)
    ct, rt, ut, vt, ft, _ = surface(reference, depsgraph)
    tree = BVHTree.FromPolygons(vt.tolist(), ft.tolist(), all_triangles=True)

    guesses = [(r, np.zeros(3)) for r in starting_rotations(us, ut)]
    ranked = sorted(guesses, key=lambda g: score(tree, points[:320], g))
    seeds = ranked[:3]
    if not any(g is guesses[0] for g in seeds):
        seeds.append(guesses[0])
    fits = [refine(tree, points[:600], g, 12) for g in seeds]
    candidates = sorted(((score(tree, points[:1200], g), i)
                         for i, g in enumerate(fits)))
    # Near-symmetric objects can fit in more than one direction. Prefer
    # the smallest turn when the surface agreement is nearly identical.
    best = candidates[0][0]
    chosen, turn = None, math.inf
    for error, i in candidates:
        if error > 1.10 * best + 0.00025:
            break
        linear = fits[i][0]
        cosine = (np.trace(linear) / np.cbrt(np.linalg.det(linear)) - 1) / 2
        angle = math.acos(np.clip(cosine, -1, 1))
        if angle < turn - math.radians(5):
            chosen, turn = fits[i], angle

    linear, shift = refine(tree, points[:4000], chosen, 12)
    _, _, distances = nearest(tree, points[4000:] @ linear.T + shift)
    median, p80 = np.quantile(distances, (0.5, 0.8))
    if median > 0.045 or p80 > 0.10:
        raise ValueError('Poor fit. Check the selection and roughly match the facing directions.')
    delta = np.eye(4)
    delta[:3, :3] = linear * (rt / rs)
    delta[:3, 3] = ct + rt * shift - delta[:3, :3] @ cs
    return delta, median * rt, rt


def align(context):
    selection = list(context.selected_objects)
    target = context.view_layer.objects.active
    if (context.mode != 'OBJECT' or len(selection) != 2 or target not in selection
            or any(o.type != 'MESH' for o in selection)):
        raise ValueError('In Object Mode select the new mesh, then Shift-select the original.')
    moving = next(o for o in selection if o != target)
    if target in moving.children_recursive:
        raise ValueError('The original is a child of the moving object. Check parenting.')
    if not moving.is_editable or any(not c.mute and c.influence for c in moving.constraints):
        raise ValueError('The moving object must be editable and free of active constraints.')
    context.view_layer.update()
    original = np.array(moving.matrix_world)
    fixed = np.array(target.matrix_world)
    delta, median, radius = register_surfaces(moving, target, context.evaluated_depsgraph_get())
    wanted = delta @ original
    if not np.isfinite(wanted).all():
        raise ValueError('Invalid transformation. No changes made.')

    # Roll back if parenting, drivers or constraints prevent a faithful fit.
    channels = ('location', 'rotation_euler', 'rotation_quaternion', 'rotation_axis_angle', 'scale')
    before = {attr: tuple(getattr(moving, attr)) for attr in channels}
    try:
        moving.matrix_world = Matrix(wanted.tolist())
        context.view_layer.update()
        actual = np.array(moving.matrix_world)
        if (not np.allclose(actual[:3, :3], wanted[:3, :3], rtol=2e-5,
                            atol=2e-5 * np.linalg.norm(wanted[:3, :3]))
                or not np.allclose(actual[:3, 3], wanted[:3, 3], rtol=2e-6, atol=2e-5 * radius)
                or not np.allclose(fixed, np.array(target.matrix_world))):
            raise ValueError('Cannot represent this fit. Check parent scale, drivers and constraints.')
    except Exception:
        for attr, value in before.items():
            setattr(moving, attr, value)
        context.view_layer.update()
        raise
    scale = np.cbrt(np.linalg.det(delta[:3, :3]))
    return f'{moving.name} fitted to {target.name} | scale ×{scale:.6g} | median gap {median:.4g} Blender units'


class OBJECT_OT_fit_mesh_to_active_surface(bpy.types.Operator):
    """Move and uniformly scale the selected mesh to fit the active mesh"""
    bl_idname = 'object.fit_mesh_to_active_surface'
    bl_label = 'Fit Mesh to Active Surface'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        try:
            message = align(context)
        except (ValueError, RuntimeError, np.linalg.LinAlgError) as exc:
            self.report({'WARNING'}, str(exc))
            return {'CANCELLED'}
        self.report({'INFO'}, message)
        return {'FINISHED'}


if __name__ == '__main__':
    previous = getattr(bpy.types, OBJECT_OT_fit_mesh_to_active_surface.__name__, None)
    if previous is not None:
        bpy.utils.unregister_class(previous)
    bpy.utils.register_class(OBJECT_OT_fit_mesh_to_active_surface)
    bpy.ops.object.fit_mesh_to_active_surface()
