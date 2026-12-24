// Backlit scrolling terminal screen with rows of monospace glyph marks, fine scanlines and dark monitor glass.
// property screen_color: color = (0.10, 0.96, 0.48)
// property bg_color: color = (0.004, 0.016, 0.014)
// property scroll_speed: number = 0.45 range(-4.0, 4.0)
// property scale: number = 2.4 range(0.5, 8.0)
// property glow: number = 2.8 range(0.1, 8.0)
// property scanlines: number = 0.55 range(0.0, 1.0)
// property screen_tex: texture = ""

fn scr_hash(p: vec2f) -> f32 {
    return fract(sin(dot(p, vec2f(127.1, 311.7))) * 43758.5453);
}

// 3x5 procedural monospace glyph mask so each cell reads as a crisp letter or digit.
fn scr_glyph(local_uv: vec2f, seed: f32) -> f32 {
    // Margins around each character cell for clean letter and line spacing.
    if (local_uv.x < 0.14 || local_uv.x > 0.86 || local_uv.y < 0.18 || local_uv.y > 0.84) {
        return 0.0;
    }
    let gx = floor(((local_uv.x - 0.14) / 0.72) * 3.0);
    let gy = 4.0 - floor(((local_uv.y - 0.18) / 0.66) * 5.0);
    let bit = gx + gy * 3.0;
    // Pick from 8 clean stroke-like glyph families using integer bit masks.
    let kind = floor(seed * 8.0);
    var lit = 0.0;
    // Left/right vertical stems and top/mid/bottom bars build recognizable glyph silhouettes.
    let left_stem = step(gx, 0.5);
    let right_stem = step(1.5, gx);
    let mid_col = step(0.5, gx) * step(gx, 1.5);
    let top_bar = step(3.5, gy);
    let mid_bar = step(1.5, gy) * step(gy, 2.5);
    let bot_bar = step(gy, 0.5);
    if (kind < 1.0) {
        lit = max(left_stem, max(top_bar, mid_bar)); // F / E
    } else if (kind < 2.0) {
        lit = max(max(left_stem, right_stem), mid_bar); // H
    } else if (kind < 3.0) {
        lit = max(max(left_stem, right_stem), max(top_bar, bot_bar)); // O / 0
    } else if (kind < 4.0) {
        lit = max(top_bar, mid_col); // T
    } else if (kind < 5.0) {
        lit = max(left_stem, bot_bar); // L
    } else if (kind < 6.0) {
        lit = max(max(top_bar, mid_bar), max(bot_bar, select(right_stem, left_stem, gy > 2.0))); // S / 5
    } else if (kind < 7.0) {
        lit = max(right_stem, max(top_bar, max(mid_bar, bot_bar))); // 3
    } else {
        lit = step(0.45, scr_hash(vec2f(bit + seed * 17.0, seed * 31.0))); // numeral/punctuation
    }
    return saturate(lit);
}

fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    let t = shader_time();
    let uv = p.uv * props.scale;
    let scrolled = vec2f(uv.x, uv.y + t * props.scroll_speed);

    // Optional user texture scrolls cleanly; when unset it samples white and shows the terminal text.
    let tex = sample_screen_tex(scrolled).rgb;

    // Monospace character grid: 10 columns by 7 rows per unit UV.
    let grid = scrolled * vec2f(10.0, 7.0);
    let cell = floor(grid);
    let lf = fract(grid);
    let fw = max(length(fwidth(grid)), 0.001);
    let detail_fade = 1.0 - smoothstep(0.38, 1.15, fw);

    let row = cell.y;
    let col = cell.x;
    let row_seed = scr_hash(vec2f(row, 1.7));
    let indent = floor(scr_hash(vec2f(row, 5.1)) * 2.0);
    let line_end = 3.0 + floor(scr_hash(vec2f(row, 9.3)) * 6.5);
    let local_col = col - floor(col / 10.0) * 10.0;
    let in_line = step(indent, local_col) * step(local_col, line_end);
    // Word spaces inside each line so rows read like real text/log lines.
    let is_space = step(0.80, scr_hash(vec2f(col * 1.3, row * 2.1)));
    let is_rule = step(0.88, row_seed);
    let is_header = step(0.72, row_seed) * (1.0 - is_rule);

    let g_seed = scr_hash(vec2f(col, row));
    let glyph_px = scr_glyph(lf, g_seed) * (1.0 - is_space) * in_line;
    let rule_px = smoothstep(0.42, 0.5, lf.y) * (1.0 - smoothstep(0.54, 0.62, lf.y)) * 0.55;
    let text_sharp = select(glyph_px, rule_px, is_rule > 0.5);
    // Smooth fallback bar at far distance (10 m) so text never flickers.
    let text_far = in_line * 0.36 * (1.0 - is_rule * 0.5);
    let ink = mix(text_far, text_sharp, detail_fade);

    // Subtle highlighted status lines and a steady blinking cursor on active rows.
    let bright_row = select(0.72, 1.18, is_header > 0.5);
    let cursor_on = step(0.5, fract(t * 1.6)) * step(abs(local_col - (line_end + 1.0)), 0.25) * step(0.6, row_seed) * (1.0 - is_rule);
    let cursor_box = cursor_on * smoothstep(0.12, 0.2, lf.x) * (1.0 - smoothstep(0.8, 0.88, lf.x))
                               * smoothstep(0.16, 0.24, lf.y) * (1.0 - smoothstep(0.76, 0.84, lf.y));

    // Fine anti-aliased CRT scanlines.
    let scan_phase = uv.y * 42.0;
    let scan_fw = max(fwidth(scan_phase), 0.001);
    let scan_fade = 1.0 - smoothstep(0.32, 1.1, scan_fw);
    let scan_val = 0.5 + 0.5 * sin(scan_phase * 6.2831853);
    let scan = mix(1.0, mix(1.0 - props.scanlines * 0.52, 1.0, scan_val), scan_fade);

    let lit = saturate(ink * bright_row + cursor_box * 1.25);
    let phosphor = mix(props.bg_color.rgb, props.screen_color.rgb * tex, lit) * scan;

    // Deep dark obsidian monitor glass with glossy coat over the glowing phosphor text.
    s.color = props.bg_color.rgb * 0.8;
    s.roughness = 0.08;
    s.metal = 0.0;
    s.coat = 0.85;
    s.coat_roughness = 0.04;
    s.emission = phosphor * props.glow;
    return s;
}
