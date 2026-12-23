#version 450
// Display transfer to an LCD image: reads a render target (rows in memory order, as the PICA
// lays them out) and writes the screen as it appears, upright. The LCDs scan out rotated, so
// a screen column is a row of the transfer's output. Downscaling averages 2x1 or 2x2 blocks
// by sampling bilinearly at the block's center.

layout(set = 2, binding = 0) uniform sampler2D src;

layout(set = 3, binding = 0) uniform Blit {
    vec4 display; // screen width, screen height, internal scale, sharpening strength
    ivec4 mode;   // x: flip, y: horizontal downscale (0/1), z: vertical downscale (0/1)
};

layout(location = 0) out vec4 color;

float luma(vec3 rgb) { return dot(rgb, vec3(0.299, 0.587, 0.114)); }

vec3 sharpen(vec3 rgb, vec2 uv, vec2 step_uv) {
    // Measure detail over a fraction of a native pixel, even at 4x internal resolution.
    vec2 dx = vec2(step_uv.x, 0.0), dy = vec2(0.0, step_uv.y);
    float l = luma(textureLod(src, uv - dx, 0.0).rgb);
    float r = luma(textureLod(src, uv + dx, 0.0).rgb);
    float t = luma(textureLod(src, uv - dy, 0.0).rgb);
    float b = luma(textureLod(src, uv + dy, 0.0).rgb);
    float y = luma(rgb);
    float detail = y - (l + r + t + b) * 0.25;
    // Reduce the gain at hard edges (text, outlines) to keep halos out of the fabric.
    float lo = min(y, min(min(l, r), min(t, b)));
    float hi = max(y, max(max(l, r), max(t, b)));
    float gain = 2.0 * display.w * (1.0 - smoothstep(0.12, 0.65, hi - lo));
    return rgb + gain * clamp(detail, -0.075, 0.075);
}

void main() {
    int sx = int(gl_FragCoord.x), sy = int(gl_FragCoord.y);
    int rows = int(display.x), column = int(display.y);
    // transfer output pixel (x, y): x along the screen's height, y along its width
    int x = column - 1 - sy;
    int y = mode.x != 0 ? rows - 1 - sx : sx;
    vec2 block = vec2(1 << mode.y, 1 << mode.z);
    vec2 texel = vec2(x, y) * block + block * 0.5;
    vec2 source_size = vec2(textureSize(src, 0));
    vec2 uv = texel / source_size;
    vec3 rgb = textureLod(src, uv, 0.0).rgb;
    if (display.w > 0.0)
        rgb = sharpen(rgb, uv, block * (0.75 * display.z) / source_size);
    color = vec4(rgb, 1.0);
}
