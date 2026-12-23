struct Vertex { @location(0) position: vec3f, @location(1) normal: vec3f, @location(2) uv: vec2f }

fn place(v: Vertex, i: u32) -> Placed {
    var p = new_placed();
    p.world = v.position;
    p.normal = v.normal;
    p.uv = v.uv;
    return p;
}

fn surface(p: Placed, front: bool) -> Surface {
    var s = new_surface(p, front);
    let q = p.world.xz * 0.5;
    let wave = 0.5 + 0.5 * sin(q.x * 3.2 + frame.time.x * 0.8) * sin(q.y * 3.2 - frame.time.x * 0.5);
    s.color = mix(vec3f(0.035, 0.08, 0.11), vec3f(0.16, 0.44, 0.50), wave);
    s.roughness = 0.9;
    s.metal = 0.0;
    return s;
}
