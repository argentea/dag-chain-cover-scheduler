# Minimum Chain Cover for DAGs

This code base computes a minimum chain cover of a DAG and emits a labeled DAG
as JSON. A Python script then renders the input DAG and labeled output DAG into
a self-contained HTML page.

The CLI also has an edge-augmentation mode enabled by default. It adds acyclic
dependency edges until the minimum chain cover is at most a requested target
count, defaulting to `8`. Among candidate additions, it searches for a result
with the smallest unit-latency critical path it can find.

For this project, a chain uses reachability in the DAG:

```text
v1 < v2 < ... < vk
```

This means each `vi` can reach `v(i+1)`. The vertices do not need to be
connected by direct input edges.

## Algorithm

1. Compute transitive closure with reverse topological bitset DP.
2. Split every vertex into a left and right copy.
3. Add bipartite edge `u_left -> v_right` if `u` can reach `v`.
4. Run Hopcroft-Karp maximum matching.
5. If the matching size is `M`, the minimum chain cover size is `n - M`.
6. Recover chains by treating matched edges as successor links.
7. For augmentation, evaluate candidate acyclic edges, recompute the cover and
   critical path, and keep the candidate set that reaches the target with the
   shortest critical path.

The output assigns every vertex:

- `chain`: the chain id.
- `position`: the index inside that chain.
- `label`: a readable label such as `v3 / C2[1]`.
- `name`: the original instruction or vertex name.

## Build

```bash
cd min_chain_cover
make
```

## Test

```bash
make test
```

The tests include deterministic cases and 1000 random DAGs. For small random
DAGs, the chain cover size is cross-checked against a brute-force maximum
antichain computation.

## Input Format

The C++ program reads an edge-list DAG:

```text
n m
u0 v0
u1 v1
...
```

Lines may contain comments after `#`.
Full-line comments of this form attach display labels to vertices:

```text
# label 7 mul r3, r1, r2
```

Example:

```text
# label 0 ld r1, [a]
# label 1 ld r2, [b]
4 3
0 1
0 3
2 3
```

## Run

Generate labeled JSON:

```bash
build/min_chain_cover \
  --input examples/compiler_schedule.txt \
  --output out/compiler_schedule.json \
  --target-chains 8
```

Render HTML:

```bash
python3 scripts/render_html.py \
  --input out/compiler_schedule.json \
  --output out/compiler_schedule.html
```

Or run all demo visualizations:

```bash
make demo
```

Generated files:

```text
out/compiler_schedule.json
out/compiler_schedule.html
out/greedy_counterexample.json
out/greedy_counterexample.html
out/layered.json
out/layered.html
```

## Output JSON Shape

```json
{
  "format": "minimum_chain_cover_labeled_dag_v1",
  "n": 4,
  "m": 3,
  "minimum_chain_count": 2,
  "matching_size": 2,
  "vertices": [
    {"id": 0, "name": "ld r1, [a]", "label": "v0: ld r1, [a] / C1[0]", "chain": 0, "position": 0}
  ],
  "edges": [
    {"from": 0, "to": 1}
  ],
  "chains": [
    {"id": 0, "vertices": [0, 1]}
  ],
  "chain_edges": [
    {"from": 0, "to": 1, "chain": 0, "original_edge": true}
  ],
  "augmentation": {
    "target_chain_count": 8,
    "added_edge_count": 1,
    "original_critical_path": 14,
    "augmented_critical_path": 14,
    "minimum_chain_count": 8,
    "added_edges": [
      {"from": 0, "to": 12}
    ]
  }
}
```

If a chain step comes from transitive reachability rather than a direct edge in
the graph being drawn, `original_edge` is `false`; the HTML renderer draws that
chain step as a dashed line. Added direct edges also carry `added_edge: true`
and are highlighted in the output panel.

The HTML page shows four panels when augmentation is present:

- Input DAG.
- Labeled DAG with the original minimum chain cover.
- Augmented chain-cover layout after edge addition.
- Output DAG after edge addition, laid out like a dependency graph with added
  edges highlighted.
