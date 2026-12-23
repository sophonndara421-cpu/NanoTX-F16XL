#!/usr/bin/env python3
"""Remove one opposite duplicate pair; preserve all other STL records verbatim.
Run from any directory: python3 /path/to/Mechanical/repair_bottom.py
Requires NumPy. Coordinates are interpreted as mm; no welding is written out.
"""
from collections import Counter, defaultdict
from pathlib import Path
import hashlib
import json
import struct
import numpy as np

HERE = Path(__file__).resolve().parent
SOURCE = HERE / 'Original_STLs' / 'NanoTX PCB Version Bottom.stl'
TARGET = HERE / 'Bottom_repaired.stl'
EXPECTED_SHA256 = 'f481067ad7a3055980e631eb62fa1ed1ff58e4b7f1785ac10063adf116af19db'
REMOVE = (7129, 7141)  # zero-based indices in the original file
DT = np.dtype([('normal', '<f4', (3,)), ('vertices', '<f4', (3, 3)), ('attr', '<u2')])


def topology(triangles, decimals=None):
    points = triangles.reshape(-1, 3)
    if decimals is not None:
        points = np.round(points, decimals)
    vertices, ids = np.unique(points, axis=0, return_inverse=True)
    faces = ids.reshape(-1, 3)
    directed = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    edges, inv, counts = np.unique(np.sort(directed, axis=1), axis=0,
                                 return_inverse=True, return_counts=True)
    balance = np.bincount(inv, weights=np.where(directed[:, 0] < directed[:, 1], 1, -1))
    adjacency, links = defaultdict(set), defaultdict(list)
    for a, b in edges:
        adjacency[int(a)].add(int(b)); adjacency[int(b)].add(int(a))
    for a, b, c in faces:
        links[int(a)].append((int(b), int(c)))
        links[int(b)].append((int(c), int(a)))
        links[int(c)].append((int(a), int(b)))

    def components(graph):
        unseen, count = set(graph), 0
        while unseen:
            count += 1
            stack = [unseen.pop()]
            while stack:
                for other in graph[stack.pop()]:
                    if other in unseen:
                        unseen.remove(other); stack.append(other)
        return count

    bad_links = 0
    for pairs in links.values():
        graph, degree = defaultdict(set), Counter()
        for a, b in pairs:
            graph[a].add(b); graph[b].add(a)
            degree[a] += 1; degree[b] += 1
        bad_links += int(any(d != 2 for d in degree.values()) or components(graph) != 1)
    _, duplicates = np.unique(np.sort(faces, axis=1), axis=0, return_counts=True)
    return dict(vertices=len(vertices), edges=len(edges), faces=len(faces),
                edge_incidence_histogram={str(k): v for k, v in sorted(Counter(counts.tolist()).items())},
                boundary_edges=int(np.sum(counts == 1)), nonmanifold_edges=int(np.sum(counts > 2)),
                orientation_conflicts_on_two_face_edges=int(np.sum((counts == 2) & (balance != 0))),
                duplicate_face_groups=int(np.sum(duplicates > 1)), nonmanifold_vertex_links=bad_links,
                connected_components=components(adjacency), euler_characteristic=len(vertices)-len(edges)+len(faces))


def measure(records):
    t = records['vertices'].astype(np.float64)
    cross = np.cross(t[:, 1]-t[:, 0], t[:, 2]-t[:, 0])
    lengths = np.linalg.norm(cross, axis=1)
    normals = records['normal'].astype(np.float64)
    normal_lengths = np.linalg.norm(normals, axis=1)
    dots = np.einsum('ij,ij->i', cross, normals)
    cosines = dots / np.maximum(lengths * normal_lengths, np.finfo(float).tiny)
    bounds = [t.min(axis=(0, 1)).tolist(), t.max(axis=(0, 1)).tolist()]
    return dict(triangles=len(t), nonfinite_coordinate_values=int(np.sum(~np.isfinite(t))),
                degenerate_triangles=int(np.sum(lengths == 0)), bounds_mm=bounds,
                dimensions_mm=(np.array(bounds[1])-bounds[0]).tolist(),
                surface_area_mm2=float(lengths.sum()/2),
                signed_volume_mm3=float(np.einsum('ij,ij->i', t[:, 0], np.cross(t[:, 1], t[:, 2])).sum()/6),
                stored_normals_nonfinite_values=int(np.sum(~np.isfinite(normals))),
                stored_normals_zero=int(np.sum(normal_lengths == 0)),
                stored_normals_opposed_to_winding=int(np.sum(cosines < 0)),
                stored_normals_over_1_degree_from_winding=int(np.sum(cosines < np.cos(np.deg2rad(1)))),
                topology_exact=topology(t), topology_5_decimal_weld=topology(t, 5))


def main():
    original = SOURCE.read_bytes()
    if hashlib.sha256(original).hexdigest() != EXPECTED_SHA256:
        raise ValueError('Unexpected source hash; refusing to apply fixed triangle indices.')
    count = struct.unpack_from('<I', original, 80)[0]
    if count != 10742 or len(original) != 84 + count * DT.itemsize:
        raise ValueError('Unexpected binary STL layout.')
    records = np.frombuffer(original, dtype=DT, offset=84)
    a, b = records['vertices'][list(REMOVE)]
    if not np.array_equal(a, b[[0, 2, 1]]):
        raise ValueError('Specified pair is not exactly coincident with opposite winding.')
    keep = np.ones(count, dtype=bool); keep[list(REMOVE)] = False
    repaired = records[keep]
    before, after = measure(records), measure(repaired)
    assert after['nonfinite_coordinate_values'] == after['degenerate_triangles'] == 0
    for key in ('topology_exact', 'topology_5_decimal_weld'):
        check = after[key]
        assert all(check[k] == 0 for k in ('boundary_edges', 'nonmanifold_edges',
                   'orientation_conflicts_on_two_face_edges', 'duplicate_face_groups', 'nonmanifold_vertex_links'))
        assert check['connected_components'] == 1
    assert before['bounds_mm'] == after['bounds_mm']
    assert after['signed_volume_mm3'] > 0
    assert np.isclose(before['signed_volume_mm3'], after['signed_volume_mm3'], rtol=0, atol=1e-8)
    output = original[:80] + struct.pack('<I', len(repaired)) + repaired.tobytes()
    TARGET.write_bytes(output)
    saved = TARGET.read_bytes()
    assert saved == output and saved[84:] == records[keep].tobytes()
    assert SOURCE.read_bytes() == original
    print(json.dumps(dict(source_sha256=EXPECTED_SHA256,
                          output_sha256=hashlib.sha256(saved).hexdigest(),
                          removed_zero_based_indices=list(REMOVE), retained_records_byte_identical=True,
                          source_unchanged=True, before=before, after=after), indent=2))


if __name__ == '__main__':
    main()
