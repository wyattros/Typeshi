#ifndef VISUAL_H
#define VISUAL_H

#include <SDL2/SDL.h>
#include <math.h>

#define RADIUS 200
#define PI 4.0 * atan(1.0)
#define DEFAULT_GAP 0

extern int GAP;

// पूर्व-गणना buffers (एक बार आवंटित, प्रत्येक फ्रेम में पुनः उपयोग)
extern double *cos_vals;
extern double *sin_vals;
extern int *bar_x_positions;
extern SDL_Color *gradient_colors;

typedef struct point
{
    int x;
    int y;
} point;

// पूर्व-गणना (जब भी RECTANGLE_COUNT/GAP/fade/रंग परिवर्तित हों, कॉल करें)
void visual_init(int rect_count, int gap, int enable_fade, int* first_color, int* second_color);
void visual_destroy(void);
void draw_rectangle(SDL_Renderer* renderer, point a, point b, point c, point d);
point rotate(point center, point p, double angle);
void draw_bar_circular(SDL_Renderer* renderer, float* input_samples, SDL_Color color, int count);
void draw_visual_circular(SDL_Renderer* renderer, float* input_samples);
void draw_bar(SDL_Renderer* renderer, float* input_samples, SDL_Color color, int count);
SDL_Color fade(int* first_color, int* second_color, int count);
void draw_visual(SDL_Renderer* renderer, float* input_samples);

#endif
