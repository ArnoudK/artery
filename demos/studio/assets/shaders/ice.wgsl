// Glacial ice with real background refraction, crystal facets and multi-layer parallax cracks.
// mode through
// property tint: color = (0.76, 0.93, 1.0)
// property deep_color: color = (0.08, 0.38, 0.66)
// property crack_scale: number = 5.0 range(1.0, 16.0)
// property frost: number = 0.24 range(0.0, 1.0)
// property depth: number = 0.14 range(0.0, 0.4)
// property thickness: number = 0.48 range(0.05, 2.0)

fn ice_hash3(p: vec3f) -> vec3f {
    var q = fract(p * vec3f(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yxz + 33.33);
    return fract((q.xxy + q.yxx) * q.zyx);
}

fn ice_noise(p: vec3f) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let u = f * f * (3.0 - 2.0 * f);
    let n000 = ice_hash3(i + vec3f(0.0, 0.0, 0.0)).x;
    let n100 = ice_hash3(i + vec3f(1.0, 0.0, 0.0)).x;
    let n010 = ice_hash3(i + vec3f(0.0, 1.0, 0.0)).x;
    let n110 = ice_hash3(i + vec3f(1.0, 1.0, 0.0)).x;
    let n001 = ice_hash3(i + vec3f(0.0, 0.0, 1.0)).x;
    let n101 = ice_hash3(i + vec3f(1.0, 0.0, 1.0)).x;
    let n011 = ice_hash3(i + vec3f(0.0, 1.0, 1.0)).x;
    let n111 = ice_hash3(i + vec3f(1.0, 1.0, 1.0)).x;
    return mix(
        mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y),
        mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y),
        u.z
    );
}

// Returns x = distance to Voronoi crystal fracture, y = cell id.
fn ice_cracks(p: vec3f) -> vec2f {
    let cell = floor(p);
    let frac = fract(p);
    var d1 = 8.0;
    var d2 = 8.0;
    var id = 0.0;
    for (var dz = -1; dz <= 1; dz++) {
        for (var dy = -1; dy <= 1; dy++) {
            for (var dx = -1; dx <= 1; dx++) {
                let off = vec3f(f32(dx), f32(dy), f32(dz));
                let h = ice_hash3(cell + off);
                let diff = off + h * 0.78 + 0.11 - frac;
                let dist = length(diff);
                if (dist < d1) {
                    d2 = d1;
                    d1 = dist;
                    id = h.y;
                } else if (dist < d2) {
                    d2 = dist;
                }
            }
        }
    }
    return vec2f(d2 - d1, id);
}

fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let n = s.shape_normal;
    let v = normalize(frame.eye.xyz - p.world);
    let ndv = saturate(dot(n, v));

    // Damp parallax and facet relief across sharp rounded bevel corners so corners stay clean crystal.
    let curv = length(fwidth(n));
    let flat_zone = (1.0 - smoothstep(0.025, 0.14, curv)) * smoothstep(0.12, 0.5, ndv);

    // Refracted ray inside ice (IOR 1.31) drives three parallax depth layers.
    let refr = refract(-v, n, 1.0 / 1.31);
    let p0 = p.world * props.crack_scale;
    let p1 = (p.world + refr * (props.depth * 0.45 * flat_zone)) * props.crack_scale;
    let p2 = (p.world + refr * (props.depth * 1.10 * flat_zone)) * (props.crack_scale * 1.35) + vec3f(4.7, 2.3, 8.1);

    let fw0 = max(length(fwidth(p0)), 0.002);
    let fw1 = max(length(fwidth(p1)), 0.002);
    let fw2 = max(length(fwidth(p2)), 0.002);
    let c0 = ice_cracks(p0);
    let c1 = ice_cracks(p1);
    let c2 = ice_cracks(p2);

    let crack_w1 = max(0.04, fw1 * 0.65);
    let crack_w2 = max(0.075, fw2 * 0.85);
    let sharp_crack = (1.0 - smoothstep(0.0, crack_w1, c1.x)) * (1.0 - smoothstep(0.32, 0.85, fw1)) * flat_zone;
    let deep_crack = (1.0 - smoothstep(0.0, crack_w2, c2.x)) * (1.0 - smoothstep(0.32, 0.85, fw2)) * flat_zone;

    // Trapped air bubbles suspended at mid-depth.
    let bubble_n = ice_noise(p1 * 3.8 + vec3f(1.3, 5.7, 2.1));
    let bubbles = smoothstep(0.77, 0.89, bubble_n) * (1.0 - smoothstep(0.28, 0.78, fw1)) * flat_zone;

    // Faceted crystal micro-normal from Voronoi cell gradient, smoothed out on tight bevels.
    let eps = max(0.025, fw0 * 0.35);
    let gx = ice_cracks(p0 + p.tangent.xyz * eps).x - c0.x;
    let b_dir = cross(n, p.tangent.xyz) * p.tangent.w;
    let gy = ice_cracks(p0 + b_dir * eps).x - c0.x;
    let facet_raw = vec2f(gx, gy) / eps * (0.24 + 0.3 * props.frost);
    let facet = clamp(facet_raw, vec2f(-0.42), vec2f(0.42)) * (1.0 - smoothstep(0.26, 0.82, fw0)) * flat_zone;
    s.normal = relief(p, n, normalize(vec3f(facet, 1.0)));

    let frost_mask = saturate(props.frost * (0.4 + 0.7 * ice_noise(p0 * 1.7)) * (0.35 + 0.65 * flat_zone));
    let internal = saturate(sharp_crack * 0.9 + deep_crack * 0.45 + bubbles * 0.55);

    // Real refraction through clear crystal body, tinted deep glacier blue by thickness.
    s.color = mix(props.tint.rgb, vec3f(0.92, 0.98, 1.0), saturate(internal * 0.78 + frost_mask * 0.42));
    s.roughness = clamp(0.06 + frost_mask * 0.34 - sharp_crack * 0.03 + (1.0 - flat_zone) * 0.08, 0.05, 0.55);
    s.metal = 0.0;
    s.coat = mix(0.35, 0.82, flat_zone);
    s.coat_roughness = mix(0.16, 0.06, flat_zone);
    s.soft = props.deep_color.rgb * 0.65;
    s.clear = saturate(0.92 - frost_mask * 0.4 - internal * 0.35);
    s.bending = 1.31;
    s.thickness = props.thickness;
    s.murk = max(vec3f(1.0) - props.deep_color.rgb, vec3f(0.05)) * 2.5;
    // Whisper of internal caustic glint without turning cracks into neon lines at night.
    s.emission = props.deep_color.rgb * (sharp_crack * 0.045 + deep_crack * 0.02);
    s.alpha = 1.0;
    return s;
}
