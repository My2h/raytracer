#version 330 core

// Progressive rendering, step 2: shows the running total that tracer.fs builds up.
// Drawn with fullscreen.vs.vert, so it runs once per window pixel, like the tracer.

out vec4 FragColor;

uniform sampler2D uAccum;   // rgb = sum of linear colours, a = number of samples

// 9.5: the book's sqrt() is the same as raising to 1/gamma, with gamma = 2.0.
// Moved here from tracer.fs: gamma must come after averaging, because
// sqrt(average) is not the same as average(sqrt), and only the first is right.
vec3 gamma_correct(vec3 color)
{
    return sqrt(max(color, vec3(0.0)));
}

void main()
{
    vec4 total = texelFetch(uAccum, ivec2(gl_FragCoord.xy), 0);
    vec3 average = total.rgb / max(total.a, 1.0);   // max: no divide by zero before the first sample
    // no clamp needed (the book's Interval::clamp): the window clamps to 0..1 itself
    FragColor = vec4(gamma_correct(average), 1.0);
}
