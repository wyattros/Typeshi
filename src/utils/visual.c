#include "sdl_manager.h"
#include "audio_processing.h"
#include "visual.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

// पूर्व-गणना buffers
double *cos_vals = NULL;
double *sin_vals = NULL;
int *bar_x_positions = NULL;
SDL_Color *gradient_colors = NULL;

// कैश्ड सेटिंग्स
static int cached_count = 0;
static int cached_gap = 0;
static int cached_fade = 0;

void visual_init(int rect_count, int gap, int enable_fade, int* first_color, int* second_color)
{
    free(cos_vals); free(sin_vals); free(bar_x_positions); free(gradient_colors);
    cos_vals = malloc(sizeof(double) * rect_count);
    sin_vals = malloc(sizeof(double) * rect_count);
    bar_x_positions = malloc(sizeof(int) * rect_count);
    gradient_colors = malloc(sizeof(SDL_Color) * rect_count);

    if (!cos_vals || !sin_vals || !bar_x_positions || !gradient_colors) {
        fprintf(stderr, "visual_init: allocation failed\n");
        exit(1);
    }

    // fade() को कॉल करने से पहले कैश्ड मान सेट करें
    cached_count = rect_count;
    cached_gap = gap;
    cached_fade = enable_fade;

    // पूर्वगणना cos/sin
    double angle_step = 2*PI / (double)rect_count;
    for (int i = 0; i < rect_count; i++) {
        double theta = angle_step * i;
        cos_vals[i] = cos(theta);
        sin_vals[i] = sin(theta);
    }

    // पूर्वगणना x positions बार के लिए
    int available = WINDOW_WIDTH - gap * (rect_count - 1);
    if (available < rect_count) available = rect_count;
    int bar_w = available / rect_count;
    if (bar_w <= 0) bar_w = 1;
    for (int i = 0; i < rect_count; i++) {
        bar_x_positions[i] = (bar_w + gap) * i;
    }

    // पूर्वगणना gradient colors
    for (int i = 0; i < rect_count; i++) {
        if (!enable_fade) {
            gradient_colors[i].r = (Uint8)first_color[0];
            gradient_colors[i].g = (Uint8)first_color[1];
            gradient_colors[i].b = (Uint8)first_color[2];
            gradient_colors[i].a = 255;
        } else {
            if (i < rect_count/2)
                gradient_colors[i] = fade(first_color, second_color, i);
            else
                gradient_colors[i] = fade(second_color, first_color, i);
        }
    }
}

void visual_destroy(void)
{
    free(cos_vals); cos_vals = NULL;
    free(sin_vals); sin_vals = NULL;
    free(bar_x_positions); bar_x_positions = NULL;
    free(gradient_colors); gradient_colors = NULL;
}

void draw_rectangle(SDL_Renderer* renderer, point a, point b, point c, point d)
{
    SDL_RenderDrawLine(renderer, a.x, a.y, b.x, b.y);
    SDL_RenderDrawLine(renderer, b.x, b.y, c.x, c.y);
    SDL_RenderDrawLine(renderer, c.x, c.y, d.x, d.y);
    SDL_RenderDrawLine(renderer, d.x, d.y, a.x, a.y);
}

void fill_rectangle(SDL_Renderer* renderer, point a, point b, point c, point d, SDL_Color color)
{
    SDL_Vertex vertices[6] = {
        { { a.x, a.y }, color, {0.0f, 0.0f} },
        { { b.x, b.y }, color, {0.0f, 0.0f} },
        { { c.x, c.y }, color, {0.0f, 0.0f} },
        { { a.x, a.y }, color, {0.0f, 0.0f} },
        { { c.x, c.y }, color, {0.0f, 0.0f} },
        { { d.x, d.y }, color, {0.0f, 0.0f} }
    };
    SDL_RenderGeometry(renderer, NULL, vertices, 6, NULL, 0);
}

point rotate(point center, point p, double angle)
{
    point res = 
    {
        .x = center.x + cos(angle) * (p.x - center.x) - sin(angle) * (p.y - center.y),
        .y = center.y + sin(angle) * (p.x - center.x) + cos(angle) * (p.y - center.y)
    };

    return res;
}

void draw_bar_circular(SDL_Renderer* renderer, float* input_samples, SDL_Color color, int count)
{
    int perimeter = (int)llround(2.0 * PI * RADIUS);
    int rectangle_count = cached_count;
    if (rectangle_count > perimeter)
        rectangle_count = perimeter;

    point center = {WINDOW_WIDTH/2, WINDOW_HEIGHT/2};
    point origin_a = {center.x - (PI*RADIUS)/rectangle_count, center.y - RADIUS};
    point origin_b = {center.x - (PI*RADIUS)/rectangle_count + perimeter/rectangle_count, center.y - RADIUS};
    point origin_c = {origin_b.x, center.y - RADIUS - input_samples[count] * AMPLIFY_POWER};
    point origin_d = {origin_a.x, center.y - RADIUS - input_samples[count] * AMPLIFY_POWER};

    // पूर्व-गणना का उपयोग करें cos/sin पुनर्गणना के बजाय
    double c = cos_vals[count];
    double s = sin_vals[count];

    point a = { center.x + c * (origin_a.x - center.x) - s * (origin_a.y - center.y),
                center.y + s * (origin_a.x - center.x) + c * (origin_a.y - center.y) };
    point b = { center.x + c * (origin_b.x - center.x) - s * (origin_b.y - center.y),
                center.y + s * (origin_b.x - center.x) + c * (origin_b.y - center.y) };
    point cpt = { center.x + c * (origin_c.x - center.x) - s * (origin_c.y - center.y),
                  center.y + s * (origin_c.x - center.x) + c * (origin_c.y - center.y) };
    point d = { center.x + c * (origin_d.x - center.x) - s * (origin_d.y - center.y),
                center.y + s * (origin_d.x - center.x) + c * (origin_d.y - center.y) };

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    fill_rectangle(renderer, a, b, cpt, d, color);
}

void draw_visual_circular(SDL_Renderer* renderer, float* input_samples)
{
    for (int i = 0; i < cached_count; i++)
    {
        SDL_Color color = gradient_colors[i];
        draw_bar_circular(renderer, input_samples, color, i);
    }
}

void draw_bar(SDL_Renderer* renderer, float* input_samples, SDL_Color color, int count)
{
    int x = bar_x_positions[count];
    if (x >= WINDOW_WIDTH) return;

    int available = WINDOW_WIDTH - cached_gap * (cached_count - 1);
    if (available < cached_count)
        available = cached_count;
    int bar_w = available / cached_count;
    if (bar_w <= 0)
        bar_w = 1;

    int h = (int)(input_samples[count] * AMPLIFY_POWER);
    if (h < 0) h = 0;
    if (h > WINDOW_HEIGHT) h = WINDOW_HEIGHT;

    SDL_Rect rect = {
        .x = x,
        .w = bar_w,
        .h = h,
        .y = WINDOW_HEIGHT - h
    };

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(renderer, &rect);
}

SDL_Color fade(int* first_color, int* second_color, int count)
{
    int res[3] = {
        first_color[0],
        first_color[1],
        first_color[2]
    };

    int diff_color[3] = {
        second_color[0] - first_color[0],
        second_color[1] - first_color[1],
        second_color[2] - first_color[2]
    };

    for (int i = 0; i < 3; i++)
    {
        res[i] += count * diff_color[i] / cached_count;
    }

    SDL_Color fade_color = {
        .r = (Uint8)res[0],
        .g = (Uint8)res[1],
        .b = (Uint8)res[2],
        .a = 255
    };

    return fade_color;
}

void draw_visual(SDL_Renderer* renderer, float* input_samples)
{
    for (int i = 0; i < cached_count; i++)
    {
        SDL_Color color = gradient_colors[i];
        draw_bar(renderer, input_samples, color, i);
    }
}
