// Luminous Fresnel rim glow that wraps silhouettes and breathes gently in day or night light.
// property rim_color: color = (0.06, 0.62, 1.0)
// property rim_power: number = 2.4 range(0.5, 8.0)
// property glow: number = 4.2 range(0.0, 10.0)
// property pulse_speed: number = 2.0 range(0.0, 10.0)
// property pulse_depth: number = 0.25 range(0.0, 1.0)

fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let v = normalize(frame.eye.xyz - p.world);
    let ndv = saturate(dot(s.normal, v));
    let fresnel = pow(max(1.0 - ndv, 0.0), props.rim_power);
    let halo = pow(max(1.0 - ndv, 0.0), max(props.rim_power * 0.45, 0.5));
    let pulse = 1.0 - props.pulse_depth * (0.5 - 0.5 * sin(shader_time() * props.pulse_speed + p.world.y * 2.2));
    let edge = saturate(fresnel * 0.9 + halo * 0.22);
    // Keep the centre grounded so the glowing rim reads cleanly in bright sun and at night.
    s.color = mix(base.color * 0.78, props.rim_color.rgb, edge * 0.35);
    s.roughness = mix(base.roughness, 0.24, edge * 0.45);
    s.coat = max(base.coat, edge * 0.4);
    s.coat_roughness = 0.14;
    s.emission = base.emission + props.rim_color.rgb * props.glow * pulse * (fresnel * 1.2 + halo * 0.14);
    return s;
}
