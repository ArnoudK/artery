// Energy force field with triplanar hexagonal cells, Fresnel shell and bright depth-intersection seam.
// mode through
// double_sided
// property color: color = (0.08, 0.56, 1.0)
// property edge_color: color = (0.68, 0.95, 1.0)
// property hex_scale: number = 7.5 range(2.0, 24.0)
// property edge_width: number = 0.28 range(0.02, 1.0)
// property pulse_speed: number = 1.4 range(0.0, 6.0)
// property glow: number = 2.6 range(0.2, 8.0)

fn ff_hex_dist(p: vec2f) -> f32 {
    let q = abs(p);
    return max(dot(q, normalize(vec2f(1.0, 1.7320508))), q.x);
}

// Returns x = distance to nearest hex border (0 at border, 0.5 at centre), y = cell hash.
fn ff_hex(uv: vec2f) -> vec2f {
    let r = vec2f(1.0, 1.7320508);
    let h = r * 0.5;
    let a = uv - r * floor(uv / r) - h;
    let b = (uv - h) - r * floor((uv - h) / r) - h;
    let gv = select(b, a, dot(a, a) < dot(b, b));
    let id = uv - gv;
    let edge = 0.5 - ff_hex_dist(gv);
    let cell = fract(sin(dot(floor(id * 2.0 + 0.5), vec2f(127.1, 311.7))) * 43758.5453);
    return vec2f(edge, cell);
}

fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let t = shader_time();
    let v = normalize(frame.eye.xyz - p.world);
    let ndv = saturate(dot(s.normal, v));
    let rim = pow(max(1.0 - ndv, 0.0), 2.4);

    // Triplanar hex pattern in world space so balls, blocks, models and clothing stay seamless.
    let w = pow(max(abs(s.shape_normal), vec3f(0.001)), vec3f(4.0));
    let wn = w / (w.x + w.y + w.z);
    let q = p.world * props.hex_scale;
    let fw = max(length(fwidth(q)), 0.001);
    let hx = ff_hex(q.yz);
    let hy = ff_hex(q.xz);
    let hz = ff_hex(q.xy);
    let edge_d = hx.x * wn.x + hy.x * wn.y + hz.x * wn.z;
    let cell_id = hx.y * wn.x + hy.y * wn.y + hz.y * wn.z;

    let line_w = max(0.055, fw * 0.9);
    let grid_raw = 1.0 - smoothstep(line_w * 0.4, line_w * 1.45, edge_d);
    let grid = grid_raw * (1.0 - smoothstep(0.32, 0.85, fw));

    // Travelling energy pulse and soft per-cell shimmer.
    let wave_pos = sin(p.world.y * 4.2 - t * props.pulse_speed * 2.4 + p.world.x * 1.1);
    let pulse = pow(max(0.5 + 0.5 * wave_pos, 0.0), 5.0);
    let cell_glow = (0.5 + 0.5 * sin(t * props.pulse_speed * 1.7 + cell_id * 6.28318)) * 0.22;

    // Bright intersection seam where the force field meets solid geometry behind it.
    let scene_d = shader_scene_depth(p);
    let gap = scene_d - shader_depth(p);
    let valid_depth = step(0.0, gap) * step(gap, 1e4);
    let contact = pow(max(1.0 - saturate(gap / max(props.edge_width, 0.01)), 0.0), 2.0) * valid_depth;

    let tint = mix(props.color.rgb, props.edge_color.rgb, saturate(contact * 0.9 + rim * 0.45 + grid * pulse * 0.5));
    s.color = props.color.rgb * 0.14;
    s.roughness = 0.25;
    s.metal = 0.0;
    s.gleam = 0.02;
    s.emission = tint * props.glow * (0.14 + cell_glow + grid * (0.68 + 0.78 * pulse) + rim * 1.2 + contact * 2.5);
    s.alpha = saturate(0.14 + cell_glow * 0.4 + grid * 0.5 + rim * 0.78 + contact * 0.95);
    return s;
}
