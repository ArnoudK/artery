// Translucent volumetric hologram with anti-aliased scanlines, upward sweep and periodic glitch.
// mode through
// double_sided
// property color: color = (0.06, 0.78, 1.0)
// property scan_density: number = 26.0 range(4.0, 80.0)
// property scan_speed: number = 1.6 range(0.0, 8.0)
// property glow: number = 3.0 range(0.2, 8.0)
// property glitch: number = 0.35 range(0.0, 1.0)
// property opacity: number = 0.62 range(0.1, 1.0)

fn holo_hash(n: f32) -> f32 {
    return fract(sin(n * 127.1 + 311.7) * 43758.5453);
}

fn bend(p: Placed, props: ShaderProps) -> vec3f {
    let t = shader_time();
    let burst = smoothstep(0.84, 0.98, sin(t * 2.3) * sin(t * 5.7 + 0.9));
    let slice = floor(p.world.y * 14.0 + floor(t * 16.0));
    let jitter = (holo_hash(slice) - 0.5) * 2.0;
    let shift = jitter * burst * props.glitch * 0.035;
    let drift = sin(t * 3.0 + p.world.y * 5.0) * 0.004 * props.glitch;
    return p.world + vec3f(shift + drift, 0.0, -shift * 0.4);
}

fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let t = shader_time();
    let v = normalize(frame.eye.xyz - p.world);
    let ndv = saturate(dot(s.normal, v));
    let rim = pow(max(1.0 - ndv, 0.0), 2.1);

    // Anti-aliased world-space scanlines; back faces soften so double-sided shells do not moire.
    let y_phase = p.world.y * props.scan_density - t * props.scan_speed * 2.5;
    let dy = max(fwidth(y_phase), 0.001);
    let fade = 1.0 - smoothstep(0.32, 1.05, dy);
    let wave = 0.5 + 0.5 * sin(y_phase * 6.2831853);
    let scan_front = mix(0.65, smoothstep(0.15, 0.85, wave), fade);
    let scan = select(0.55, scan_front, front);
    let side = select(0.42, 1.0, front);

    // Rising bright carrier bar and occasional glitch flash.
    let sweep = pow(max(0.5 + 0.5 * sin(p.world.y * 2.8 - t * props.scan_speed * 1.4), 0.0), 8.0);
    let flicker = 0.92 + 0.08 * sin(t * 23.0 + holo_hash(floor(t * 12.0)) * 6.28);
    let band = step(0.86, holo_hash(floor(p.world.y * 9.0) + floor(t * 10.0))) * props.glitch;
    let energy = (0.24 + 0.52 * scan + 1.05 * rim + 0.8 * sweep + 0.45 * band) * flicker * side;

    let core = mix(props.color.rgb, vec3f(0.76, 0.97, 1.0), saturate(rim * 0.55 + sweep * 0.4));
    // Pure projected light with no plastic specular highlight from the sun.
    s.color = vec3f(0.0);
    s.roughness = 1.0;
    s.metal = 0.0;
    s.gleam = 0.0;
    s.emission = core * props.glow * energy;
    s.alpha = saturate(props.opacity * side * (0.22 + 0.42 * scan + 0.88 * rim + 0.35 * sweep));
    return s;
}
