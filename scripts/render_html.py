#!/usr/bin/env python3

import argparse
import html
import json
import math
from collections import defaultdict, deque


PALETTE = [
    "#2563eb",
    "#dc2626",
    "#16a34a",
    "#9333ea",
    "#ea580c",
    "#0891b2",
    "#be123c",
    "#4d7c0f",
    "#7c3aed",
    "#0f766e",
]


def parse_args():
    parser = argparse.ArgumentParser(description="Render a labeled DAG JSON file as a self-contained HTML page.")
    parser.add_argument("--input", "-i", required=True, help="JSON file produced by min_chain_cover")
    parser.add_argument("--output", "-o", required=True, help="HTML output path")
    return parser.parse_args()


def color_for_chain(chain_id):
    if chain_id is None or chain_id < 0:
        return "#64748b"
    return PALETTE[chain_id % len(PALETTE)]


def topo_layout(data):
    n = data["n"]
    adj = [[] for _ in range(n)]
    indegree = [0] * n
    for edge in data["edges"]:
        u = edge["from"]
        v = edge["to"]
        adj[u].append(v)
        indegree[v] += 1

    q = deque(v for v in range(n) if indegree[v] == 0)
    order = []
    while q:
        u = q.popleft()
        order.append(u)
        for v in adj[u]:
            indegree[v] -= 1
            if indegree[v] == 0:
                q.append(v)

    if len(order) != n:
        raise ValueError("input graph is not acyclic")

    level = [0] * n
    for u in order:
        for v in adj[u]:
            level[v] = max(level[v], level[u] + 1)

    layers = defaultdict(list)
    for v in range(n):
        layers[level[v]].append(v)

    max_level = max(layers.keys(), default=0)
    max_layer_size = max((len(layer) for layer in layers.values()), default=1)
    width = max(760, 230 * max_level + 240)
    height = max(360, 112 * max_layer_size + 120)

    positions = {}
    for layer_index in range(max_level + 1):
        layer = layers[layer_index]
        spacing = height / (len(layer) + 1)
        for i, v in enumerate(layer):
            positions[v] = (110 + 230 * layer_index, spacing * (i + 1))

    return positions, width, height


def chain_layout(data):
    chains = data["chains"]
    max_chain_len = max((len(chain["vertices"]) for chain in chains), default=1)
    width = max(760, 220 * (max_chain_len - 1) + 260)
    height = max(360, 118 * len(chains) + 90)

    positions = {}
    for chain in chains:
        chain_id = chain["id"]
        vertices = chain["vertices"]
        y = 74 + chain_id * 118
        for i, v in enumerate(vertices):
            positions[v] = (120 + i * 220, y)

    return positions, width, height


def svg_defs():
    return """
      <defs>
        <marker id="arrow-gray" markerWidth="10" markerHeight="10" refX="9" refY="3" orient="auto" markerUnits="strokeWidth">
          <path d="M0,0 L0,6 L9,3 z" fill="#94a3b8" />
        </marker>
        <marker id="arrow-dark" markerWidth="10" markerHeight="10" refX="9" refY="3" orient="auto" markerUnits="strokeWidth">
          <path d="M0,0 L0,6 L9,3 z" fill="#334155" />
        </marker>
      </defs>
    """


def edge_line(edge, positions, stroke, width=1.6, dashed=False, marker="arrow-gray"):
    x1, y1 = positions[edge["from"]]
    x2, y2 = positions[edge["to"]]
    dx = x2 - x1
    dy = y2 - y1
    length = math.hypot(dx, dy)
    if length > 24:
        shrink = min(90, max(0, (length - 16) / 2))
        x1 += dx / length * shrink
        y1 += dy / length * shrink
        x2 -= dx / length * shrink
        y2 -= dy / length * shrink
    dash = ' stroke-dasharray="6 5"' if dashed else ""
    return (
        f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" '
        f'stroke="{stroke}" stroke-width="{width}"{dash} marker-end="url(#{marker})" />'
    )


def fit_label(text, max_chars=24):
    if len(text) <= max_chars:
        return text
    return text[: max_chars - 3] + "..."


def draw_node(vertex, position, labeled):
    x, y = position
    chain = vertex.get("chain", -1)
    color = color_for_chain(chain) if labeled else "#475569"
    fill = "#eef6ff" if labeled else "#f8fafc"
    title = f'v{vertex["id"]}'
    if labeled:
        title += f' | C{chain + 1}[{vertex.get("position", 0)}]'
    name = fit_label(vertex.get("name", f'v{vertex["id"]}'))
    safe_title = html.escape(title)
    safe_name = html.escape(name)
    width = 172
    height = 54
    rx = x - width / 2
    ry = y - height / 2
    return f"""
      <g>
        <rect x="{rx:.1f}" y="{ry:.1f}" width="{width}" height="{height}" rx="7" fill="{fill}" stroke="{color}" stroke-width="2.5" />
        <text x="{x:.1f}" y="{y - 6:.1f}" text-anchor="middle" class="node-id">{safe_title}</text>
        <text x="{x:.1f}" y="{y + 13:.1f}" text-anchor="middle" class="node-label">{safe_name}</text>
      </g>
    """


def draw_original_svg(data):
    positions, width, height = topo_layout(data)
    vertices = {vertex["id"]: vertex for vertex in data["vertices"]}

    parts = [f'<svg viewBox="0 0 {width} {height}" role="img">', svg_defs()]
    parts.append('<rect width="100%" height="100%" fill="#ffffff" />')
    for edge in data["edges"]:
        parts.append(edge_line(edge, positions, "#94a3b8", marker="arrow-gray"))
    for vertex_id in range(data["n"]):
        parts.append(draw_node(vertices[vertex_id], positions[vertex_id], labeled=False))
    parts.append("</svg>")
    return "\n".join(parts)


def draw_labeled_svg(data, highlight_added=False):
    positions, width, height = chain_layout(data)
    vertices = {vertex["id"]: vertex for vertex in data["vertices"]}
    chain_edge_keys = {(edge["from"], edge["to"]) for edge in data["chain_edges"]}

    parts = [f'<svg viewBox="0 0 {width} {height}" role="img">', svg_defs()]
    parts.append('<rect width="100%" height="100%" fill="#ffffff" />')

    for chain in data["chains"]:
        y = 74 + chain["id"] * 118
        color = color_for_chain(chain["id"])
        parts.append(
            f'<text x="18" y="{y + 5:.1f}" class="chain-label" fill="{color}">C{chain["id"] + 1}</text>'
        )

    for edge in data["edges"]:
        if (edge["from"], edge["to"]) not in chain_edge_keys:
            added = highlight_added and edge.get("added", False)
            parts.append(
                edge_line(
                    edge,
                    positions,
                    "#f97316" if added else "#cbd5e1",
                    width=2.4 if added else 1.2,
                    dashed=added,
                    marker="arrow-dark" if added else "arrow-gray",
                )
            )

    for edge in data["chain_edges"]:
        added = highlight_added and edge.get("added_edge", False)
        color = "#f97316" if added else color_for_chain(edge["chain"])
        parts.append(
            edge_line(
                edge,
                positions,
                color,
                width=4.2 if added else 3.2,
                dashed=not edge.get("original_edge", False),
                marker="arrow-dark",
            )
        )

    for vertex_id in range(data["n"]):
        parts.append(draw_node(vertices[vertex_id], positions[vertex_id], labeled=True))
    parts.append("</svg>")
    return "\n".join(parts)


def draw_output_svg(data):
    output = data["augmentation"]
    positions, width, height = topo_layout(output)
    vertices = {vertex["id"]: vertex for vertex in output["vertices"]}

    parts = [f'<svg viewBox="0 0 {width} {height}" role="img">', svg_defs()]
    parts.append('<rect width="100%" height="100%" fill="#ffffff" />')

    for edge in output["edges"]:
        added = edge.get("added", False)
        parts.append(
            edge_line(
                edge,
                positions,
                "#f97316" if added else "#cbd5e1",
                width=3.4 if added else 1.25,
                dashed=added,
                marker="arrow-dark" if added else "arrow-gray",
            )
        )

    for vertex_id in range(output["n"]):
        parts.append(draw_node(vertices[vertex_id], positions[vertex_id], labeled=True))
    parts.append("</svg>")
    return "\n".join(parts)


def render_html(data):
    original_svg = draw_original_svg(data)
    labeled_svg = draw_labeled_svg(data)
    augmentation = data.get("augmentation")
    augmented_chain_svg = draw_labeled_svg(augmentation, highlight_added=True) if augmentation else ""
    output_svg = draw_output_svg(data) if augmentation else ""
    title = "Compiler DAG Minimum Chain Cover"
    summary = (
        f'{data["n"]} vertices, {data["m"]} edges, '
        f'minimum chain cover size {data["minimum_chain_count"]}'
    )
    if augmentation:
        summary += (
            f', target {augmentation["target_chain_count"]}, '
            f'augmented cover {augmentation["minimum_chain_count"]}, '
            f'critical path {augmentation["original_critical_path"]}'
            f' -> {augmentation["augmented_critical_path"]}, '
            f'added edges {augmentation["added_edge_count"]}'
        )
    grid_class = "grid four" if augmentation else "grid"
    augmented_section = ""
    if augmentation:
        augmented_section = f"""
      <section>
        <h2>Augmented Chain Cover Layout</h2>
        <div class="canvas">{augmented_chain_svg}</div>
      </section>
      <section>
        <h2>Output DAG With Added Edges</h2>
        <div class="canvas">{output_svg}</div>
      </section>"""

    return f"""<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>{html.escape(title)}</title>
  <style>
    :root {{
      color-scheme: light;
      font-family: Inter, ui-sans-serif, system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
      color: #0f172a;
      background: #f8fafc;
    }}
    body {{
      margin: 0;
      padding: 24px;
    }}
    main {{
      max-width: 1840px;
      margin: 0 auto;
    }}
    header {{
      margin-bottom: 18px;
    }}
    h1 {{
      margin: 0 0 6px;
      font-size: 24px;
      font-weight: 700;
    }}
    .summary {{
      margin: 0;
      color: #475569;
      font-size: 14px;
    }}
    .grid {{
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 16px;
    }}
    .grid.four {{
      grid-template-columns: repeat(2, minmax(0, 1fr));
    }}
    section {{
      background: #ffffff;
      border: 1px solid #e2e8f0;
      border-radius: 8px;
      overflow: hidden;
    }}
    h2 {{
      margin: 0;
      padding: 12px 14px;
      border-bottom: 1px solid #e2e8f0;
      font-size: 15px;
      font-weight: 650;
    }}
    .canvas {{
      overflow: auto;
    }}
    svg {{
      display: block;
      min-width: 100%;
      height: auto;
    }}
    .node-id {{
      font-size: 10px;
      font-weight: 750;
      fill: #475569;
    }}
    .node-label {{
      font-size: 10.5px;
      font-weight: 650;
      fill: #0f172a;
    }}
    .chain-label {{
      font-size: 13px;
      font-weight: 750;
    }}
    @media (max-width: 840px) {{
      body {{
        padding: 14px;
      }}
      .grid {{
        grid-template-columns: 1fr;
      }}
    }}
  </style>
</head>
<body>
  <main>
    <header>
      <h1>{html.escape(title)}</h1>
      <p class="summary">{html.escape(summary)}</p>
    </header>
    <div class="{grid_class}">
      <section>
        <h2>Input DAG</h2>
        <div class="canvas">{original_svg}</div>
      </section>
      <section>
        <h2>Labeled DAG With Minimum Chain Cover</h2>
        <div class="canvas">{labeled_svg}</div>
      </section>{augmented_section}
    </div>
  </main>
</body>
</html>
"""


def main():
    args = parse_args()
    with open(args.input, "r", encoding="utf-8") as handle:
        data = json.load(handle)
    if data.get("format") != "minimum_chain_cover_labeled_dag_v1":
        raise ValueError("unexpected JSON format")
    page = render_html(data)
    with open(args.output, "w", encoding="utf-8") as handle:
        handle.write(page)


if __name__ == "__main__":
    main()
