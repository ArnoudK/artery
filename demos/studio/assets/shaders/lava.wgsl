// Molten lava with craggy dark basalt crust, narrow crimson-to-orange-to-yellow fissures and parallax magma depth.
// property hot_color: color = (1.0, 0.52, 0.03)
// property mid_color: color = (1.0, 0.10, 0.004)
// property crust_color: color = (0.045, 0.038, 0.038)
// property scale: number = 3.4 range(0.5, 12.0)
// property flow_speed: number = 0.35 range(0.0, 2.0)
// property heat: number = 2.6 range(0.2, 8.0)
// property depth: number = 0.11 range(0.0, 0.25)

fn lava_hash3(p: vec3f) -> vec3f {
    var q = fract(p * vec3f(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yxz + 33.33);
    return fract((q.xxy + q.yxx) * q.zyx);
}

fn lava_noise(p: vec3f) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let u = f * f * (3.0 - 2.0 * f);
    let n000 = lava_hash3(i + vec3f(0.0, 0.0, 0.0)).x;
    let n100 = lava_hash3(i + vec3f(1.0, 0.0, 0.0)).x;
    let n010 = lava_hash3(i + vec3f(0.0, 1.0, 0.0)).x;
    let n110 = lava_hash3(i + vec3f(1.0, 1.0, 0.0)).x;
    let n001 = lava_hash3(i + vec3f(0.0, 0.0, 1.0)).x;
    let n101 = lava_hash3(i + vec3f(1.0, 0.0, 1.0)).x;
    let n011 = lava_hash3(i + vec3f(0.0, 1.0, 1.0)).x;
    let n111 = lava_hash3(i + vec3f(1.0, 1.0, 1.0)).x;
    return mix(
        mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y),
        mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y),
        u.z
    );
}

fn lava_fbm(p: vec3f) -> f32 {
    var v = 0.0;
    var a = 0.5;
    var q = p;
    for (var i = 0; i < 4; i++) {
        v += a * lava_noise(q);
        q = q * 2.04 + vec3f(9.2, 4.7, 11.3);
        a *= 0.5;
    }
    return v;
}

// 3D Voronoi border distance warped by slow convection; 0 at fissure centres, high on rock plates.
fn lava_plates(p: vec3f, t: f32) -> f32 {
    let warp = vec3f(
        lava_fbm(p * 0.65 + vec3f(t * 0.35, 0.0, 0.0)),
        lava_fbm(p * 0.65 + vec3f(0.0, t * 0.30, 3.1)),
        lava_fbm(p * 0.65 + vec3f(5.2, 0.0, -t * 0.28))
    );
    let q = p + (warp - 0.5) * 1.1;
    let cell = floor(q);
    let frac = fract(q);
    var d1 = 8.0;
    var d2 = 8.0;
    for (var dz = -1; dz <= 1; dz++) {
        for (var dy = -1; dy <= 1; dy++) {
            for (var dx = -1; dx <= 1; dx++) {
                let off = vec3f(f32(dx), f32(dy), f32(dz));
                let jitter = lava_hash3(cell + off) * 0.72 + 0.14;
                let diff = off + jitter - frac;
                let dist = length(diff);
                if (dist < d1) {
                    d2 = d1;
                    d1 = dist;
                } else if (dist < d2) {
                    d2 = dist;
                }
            }
        }
    }
    return d2 - d1;
}

fn lava_rock_height(p: vec3f, t: f32) -> f32 {
    let plate = lava_plates(p, t);
    let crag = lava_fbm(p * 4.4);
    let ridge = smoothstep(0.04, 0.18, plate);
    return ridge * (0.55 + 0.45 * crag);
}

fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let t = shader_time() * props.flow_speed;
    let n = s.shape_normal;
    let v = normalize(frame.eye.xyz - p.world);
    let ndv = max(abs(dot(n, v)), 0.28);
    // Project view direction onto the surface plane for deep parallax beneath the basalt crust.
    let v_tan = (v - n * dot(v, n)) / ndv;

    let pos_top = p.world * props.scale + vec3f(0.0, -t * 0.18, t * 0.12);
    let pos_mid = pos_top - v_tan * (props.depth * props.scale * 0.65) + vec3f(0.0, -t * 0.38, t * 0.25);
    let pos_deep = pos_top - v_tan * (props.depth * props.scale * 1.5) + vec3f(t * 0.24, -t * 0.62, 0.0);

    let plate_top = lava_plates(pos_top, t);
    let fine_crack = lava_plates(pos_top * 2.15 + vec3f(3.7, 1.9, 6.1), t * 0.6);
    let crag = lava_fbm(pos_top * 4.4);
    let grit = lava_noise(pos_top * 11.0);

    // Narrow primary fissures + hairline cooling cracks so craggy basalt crust dominates.
    let primary_open = 1.0 - smoothstep(0.035, 0.155, plate_top + (crag - 0.5) * 0.055);
    let fine_open = (1.0 - smoothstep(0.015, 0.068, fine_crack)) * 0.42;
    let open_magma = saturate(max(primary_open, fine_open));
    let rock = 1.0 - open_magma;

    // Two parallax magma layers tucked beneath the basalt lip.
    let mid_vein = 1.0 - smoothstep(0.02, 0.16, lava_plates(pos_mid, t));
    let deep_flow = lava_fbm(pos_deep * 1.9);
    let surge = 0.84 + 0.24 * sin(t * 2.8 + deep_flow * 6.28318);

    // Craggy volcanic rock relief normal that fades cleanly at distance.
    let fw = max(length(fwidth(pos_top)), 0.002);
    let eps = max(0.02, fw * 0.4);
    let h0 = lava_rock_height(pos_top, t);
    let h_u = lava_rock_height(pos_top + p.tangent.xyz * eps, t);
    let b_dir = cross(n, p.tangent.xyz) * p.tangent.w;
    let h_v = lava_rock_height(pos_top + b_dir * eps, t);
    let bump_fade = 1.0 - smoothstep(0.22, 0.78, fw);
    let grad = clamp(vec2f((h0 - h_u) / eps, (h0 - h_v) / eps), vec2f(-2.5), vec2f(2.5)) * rock * 0.65 * bump_fade;
    s.normal = relief(p, n, normalize(vec3f(grad, 1.0)));

    // Dark crimson edge -> fiery molten orange -> narrow incandescent yellow-orange centre vein.
    let edge_heat = saturate(open_magma * 1.35);
    let core_temp = saturate(primary_open * primary_open * (0.38 + 0.75 * deep_flow + 0.35 * mid_vein));
    let dark_red = vec3f(0.32, 0.008, 0.0);
    let red_to_orange = mix(dark_red, props.mid_color.rgb, smoothstep(0.12, 0.68, edge_heat));
    let magma_col = mix(red_to_orange, props.hot_color.rgb, smoothstep(0.52, 0.94, core_temp));

    // Cooling red-black scorched basalt edge right beside the molten channel.
    let warm_lip = smoothstep(0.05, 0.32, primary_open) * rock;
    let basalt = props.crust_color.rgb * (0.62 + 0.52 * crag + 0.22 * grit);
    s.color = mix(dark_red * 0.35, basalt, rock);
    s.roughness = mix(0.32, clamp(0.94 - 0.16 * crag, 0.74, 0.96), rock);
    s.metal = mix(0.0, 0.06, rock);
    let intensity = open_magma * (0.35 + 0.85 * edge_heat + 1.35 * core_temp * core_temp) + warm_lip * 0.18;
    s.emission = magma_col * props.heat * surge * intensity;
    return s;
}
