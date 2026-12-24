// A surface shader for the demo. Properties are declared in comments and set from a paint part.
// property tint: color = (1.0, 0.45, 0.15, 1.0)
// property glow: float = 1.6 range(0.0, 10.0)
// property pattern: texture = "leaf.png"

// surface receives the placed point, which side faces the eye, the standard material's base
// surface, and properties by name. Colours are vec4f, numbers f32, textures sample_<name>(uv).
fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let wave = 0.5 + 0.5 * sin(p.world.y * 5.0 + frame.time.z * 2.0);
    let ink = sample_pattern(p.uv * 2.0).rgb;
    s.color = mix(base.color, props.tint.rgb * (0.35 + 0.65 * ink), 0.8);
    s.emission = props.tint.rgb * props.glow * (0.25 + 0.75 * wave);
    s.roughness = 0.35;
    return s;
}
