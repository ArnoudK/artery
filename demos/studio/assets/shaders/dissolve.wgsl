// World-space 3D dissolve with charred inner lip, fiery orange ember edge and matching dissolved shadows.
// mode holes
// double_sided
// property edge_color: color = (1.0, 0.14, 0.005)
// property amount: number = 0.42 range(0.0, 1.0)
// property edge_width: number = 0.095 range(0.01, 0.3)
// property scale: number = 4.5 range(0.5, 20.0)
// property glow: number = 3.6 range(0.0, 10.0)
// property pulse: number = 0.12 range(0.0, 0.5)

fn dis_hash3(p: vec3f) -> f32 {
    let q = fract(p * 0.1031);
    let r = q + dot(q, q.yzx + 33.33);
    return fract((r.x + r.y) * r.z);
}

fn dis_noise(p: vec3f) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let u = f * f * (3.0 - 2.0 * f);
    let n000 = dis_hash3(i + vec3f(0.0, 0.0, 0.0));
    let n100 = dis_hash3(i + vec3f(1.0, 0.0, 0.0));
    let n010 = dis_hash3(i + vec3f(0.0, 1.0, 0.0));
    let n110 = dis_hash3(i + vec3f(1.0, 1.0, 0.0));
    let n001 = dis_hash3(i + vec3f(0.0, 0.0, 1.0));
    let n101 = dis_hash3(i + vec3f(1.0, 0.0, 1.0));
    let n011 = dis_hash3(i + vec3f(0.0, 1.0, 1.0));
    let n111 = dis_hash3(i + vec3f(1.0, 1.0, 1.0));
    let nx00 = mix(n000, n100, u.x);
    let nx10 = mix(n010, n110, u.x);
    let nx01 = mix(n001, n101, u.x);
    let nx11 = mix(n011, n111, u.x);
    return mix(mix(nx00, nx10, u.y), mix(nx01, nx11, u.y), u.z);
}

fn dis_fbm(p: vec3f) -> f32 {
    var v = 0.0;
    var a = 0.52;
    var q = p;
    for (var i = 0; i < 4; i++) {
        v += a * dis_noise(q);
        q = q * 2.07 + vec3f(13.1, 7.7, 5.3);
        a *= 0.5;
    }
    return v;
}

fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let n = dis_fbm(p.world * props.scale);
    let cut = clamp(props.amount + sin(shader_time() * 1.15) * props.pulse, 0.0, 1.0);
    if (n < cut) {
        s.alpha = 0.0;
        return s;
    }
    s.alpha = 1.0;
    let band = saturate((n - cut) / max(props.edge_width, 0.005));
    let ember = 1.0 - smoothstep(0.0, 0.62, band);
    let char_band = (1.0 - smoothstep(0.32, 1.0, band));
    let hot_core = 1.0 - smoothstep(0.0, 0.22, band);
    // Deep crimson-red tail -> vivid orange ember -> bright golden-orange tip that keeps hue under AgX.
    let dark_red = vec3f(0.45, 0.02, 0.0);
    let hot_tip = vec3f(1.0, 0.42, 0.015);
    let fire = mix(dark_red, props.edge_color.rgb, smoothstep(0.0, 0.55, ember));
    let ember_col = mix(fire, hot_tip, hot_core * 0.72);
    s.color = mix(base.color, vec3f(0.018, 0.014, 0.014), char_band * 0.92);
    s.roughness = mix(base.roughness, 0.94, char_band * 0.85);
    s.emission = base.emission + ember_col * props.glow * (ember * 0.95 + hot_core * 0.85);
    return s;
}
