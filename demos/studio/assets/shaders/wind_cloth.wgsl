// Wind-blown cloth that billows with scene wind (and shadows follow), with smooth fold shading, weave and cloth sheen.
// double_sided
// property strength: number = 0.055 range(0.0, 0.35)
// property speed: number = 3.0 range(0.0, 8.0)
// property frequency: number = 5.5 range(1.0, 16.0)
// property flutter: number = 0.45 range(0.0, 1.0)
// property sheen_strength: number = 0.42 range(0.0, 1.0)

fn wc_wind() -> vec4f {
    let w = shader_wind();
    let spd = length(w);
    if (spd > 0.05) {
        return vec4f(w / spd, clamp(spd * 0.2, 0.35, 1.8));
    }
    return vec4f(normalize(vec3f(0.8, 0.0, 0.6)), 0.35);
}

fn wc_disp(world: vec3f, free: f32, props: ShaderProps) -> vec3f {
    let wd = wc_wind();
    let dir = wd.xyz;
    let power = wd.w;
    let side = normalize(cross(vec3f(0.0, 1.0, 0.0), dir));
    let t = shader_time() * props.speed * (0.75 + 0.25 * power);

    let free_sway = pow(free, 1.3);
    // Travelling diagonal cloth waves in world space so folds match across every UV layout.
    let along = dot(world, dir) * props.frequency;
    let across = dot(world, side) * (props.frequency * 0.65);
    let ph1 = along - world.y * (props.frequency * 1.1) - t;
    let ph2 = along * 1.75 + world.y * (props.frequency * 0.85) - t * 1.65 + across * 0.6;
    let ph3 = along * 3.1 - world.y * (props.frequency * 1.6) - t * 2.7;

    let wave = 0.68 * sin(ph1) + 0.24 * sin(ph2) + 0.12 * props.flutter * sin(ph3);
    let push_dir = (0.55 * free_sway + 0.36 * wave * free) * props.strength * power;
    let push_side = (0.48 * wave * free) * props.strength * power;
    let lift = (0.5 + 0.5 * sin(ph1)) * props.strength * 0.14 * free_sway;
    return dir * push_dir + side * push_side + vec3f(0.0, lift, 0.0);
}

fn bend(p: Placed, props: ShaderProps) -> vec3f {
    let free = smoothstep(0.02, 0.85, saturate(p.uv.y));
    return p.world + wc_disp(p.world, free, props);
}

fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let n = s.shape_normal;
    let t_dir = normalize(p.tangent.xyz);
    let b_dir = normalize(cross(n, t_dir) * p.tangent.w);
    let free = smoothstep(0.02, 0.85, saturate(p.uv.y));

    // Smooth world-space derivative of the wave displacement for crisp cloth fold shading.
    let eps = 0.02;
    let d0 = wc_disp(p.world, free, props);
    let d_u = (wc_disp(p.world + t_dir * eps, free, props) - d0) / eps * 1.5;
    let d_v = (wc_disp(p.world + b_dir * eps, free, props) - d0) / eps * 1.5;
    var bent_n = normalize(cross(t_dir + d_u, b_dir + d_v) * p.tangent.w);
    if (dot(bent_n, n) < 0.0) {
        bent_n = -bent_n;
    }
    let fold_n = normalize(mix(n, bent_n, 0.72));

    // Fine woven linen thread micro-normal that fades cleanly at distance (no shimmer at 10 m).
    let weave_uv = p.uv * 72.0;
    let fw = max(length(fwidth(weave_uv)), 0.001);
    let fade = 1.0 - smoothstep(0.26, 0.88, fw);
    let wx = sin(weave_uv.x * 6.2831853);
    let wy = sin(weave_uv.y * 6.2831853);
    let weave = vec2f(wx * 0.065 * fade, wy * 0.065 * fade);
    s.normal = relief(p, fold_n, normalize(vec3f(weave, 1.0)));

    let wd = wc_wind();
    let t_wave = shader_time() * props.speed * (0.75 + 0.25 * wd.w);
    let fold_phase = dot(p.world, wd.xyz) * props.frequency - p.world.y * (props.frequency * 1.1) - t_wave;
    let fold_shade = 1.0 + (0.16 * sin(fold_phase) + 0.08 * cos(fold_phase * 1.75)) * free;
    let thread = 1.0 + (wx * wy) * 0.03 * fade;
    s.color = base.color * thread * fold_shade;
    s.roughness = clamp(max(base.roughness, 0.82), 0.65, 0.96);
    s.metal = 0.0;
    // Colour-matched fabric sheen so deep cloth colours stay rich instead of turning chalky.
    s.sheen = (base.color * 1.15 + vec3f(0.03)) * props.sheen_strength * 0.65;
    s.sheen_roughness = 0.52;
    // Soft sunlight coming through thin woven fabric.
    s.thin = base.color * (0.28 * props.sheen_strength + 0.10);
    return s;
}
