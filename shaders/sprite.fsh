precision mediump float;
uniform vec2 uTexSize;
uniform sampler2D uTextureUnit;
uniform bool uIsTransparency;
varying vec2 vTexture;

void main() {
#ifdef FILTER
    vec4 color = texture2D(uTextureUnit, vTexture / uTexSize);
#else
    vec4 color = texture2D(uTextureUnit, (floor(vTexture) + 0.5) / uTexSize);
#endif
    if (uIsTransparency && color.a < 0.5)
        discard;
    gl_FragColor = vec4(color.rgb, 1.0);
}
