#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>

#define MAX_PATH_LEN 4096
#define STATUS_BAR_HEIGHT 30

typedef struct ViewerState {
    SDL_Texture *texture;
    int image_width;
    int image_height;
    float zoom;
    float offset_x;
    float offset_y;
    double angle;
    SDL_RendererFlip flip;
} ViewerState;

typedef struct ImageList {
    char **paths;
    int count;
    int current_index;
} ImageList;

static const char *get_file_name_part(const char *path);

static float min_float(float a, float b)
{
    return (a < b) ? a : b;
}

static float max_float(float a, float b)
{
    return (a > b) ? a : b;
}

static float get_fit_zoom(int window_width, int window_height, int image_width, int image_height)
{
    float scale_x = (float)window_width / (float)image_width;
    float scale_y = (float)window_height / (float)image_height;
    return min_float(scale_x, scale_y);
}

static int angle_swaps_dimensions(double angle)
{
    int normalized = (int)angle;

    while (normalized < 0)
    {
        normalized += 360;
    }
    normalized %= 360;

    return (normalized == 90 || normalized == 270);
}

static void get_view_dimensions(ViewerState *state, int *view_width, int *view_height)
{
    if (angle_swaps_dimensions(state->angle))
    {
        *view_width = state->image_height;
        *view_height = state->image_width;
    }
    else
    {
        *view_width = state->image_width;
        *view_height = state->image_height;
    }
}

static void clamp_offsets(ViewerState *state, int window_width, int window_height)
{
    int view_width;
    int view_height;
    int available_height = window_height - STATUS_BAR_HEIGHT;
    float scaled_width;
    float scaled_height;
    float limit_x = max_float(0.0f, (scaled_width - window_width) / 2.0f);
    float limit_y;

    if (available_height < 1)
    {
        available_height = 1;
    }

    get_view_dimensions(state, &view_width, &view_height);
    scaled_width = view_width * state->zoom;
    scaled_height = view_height * state->zoom;
    limit_x = max_float(0.0f, (scaled_width - window_width) / 2.0f);
    limit_y = max_float(0.0f, (scaled_height - available_height) / 2.0f);

    if (state->offset_x < -limit_x) {
        state->offset_x = -limit_x;
    }
    if (state->offset_x > limit_x) {
        state->offset_x = limit_x;
    }
    if (state->offset_y < -limit_y) {
        state->offset_y = -limit_y;
    }
    if (state->offset_y > limit_y) {
        state->offset_y = limit_y;
    }
}

static void reset_view(ViewerState *state, int window_width, int window_height)
{
    int view_width;
    int view_height;
    int available_height = window_height - STATUS_BAR_HEIGHT;

    if (available_height < 1)
    {
        available_height = 1;
    }

    get_view_dimensions(state, &view_width, &view_height);
    state->zoom = get_fit_zoom(window_width, available_height, view_width, view_height);
    state->offset_x = 0.0f;
    state->offset_y = 0.0f;
    state->flip = SDL_FLIP_NONE;
}

static int get_initial_window_size(int image_size, int display_size)
{
    int padded_size = display_size - 120;

    if (padded_size < 300) {
        padded_size = display_size;
    }

    if (image_size < padded_size) {
        return image_size;
    }

    return padded_size;
}

static const unsigned char *get_glyph_rows(char c)
{
    static const unsigned char space[7] = {0, 0, 0, 0, 0, 0, 0};
    static const unsigned char dash[7] = {0, 0, 0, 31, 0, 0, 0};
    static const unsigned char plus[7] = {0, 4, 4, 31, 4, 4, 0};
    static const unsigned char slash[7] = {1, 2, 4, 8, 16, 0, 0};
    static const unsigned char colon[7] = {0, 4, 0, 0, 4, 0, 0};
    static const unsigned char zero[7] = {14, 17, 19, 21, 25, 17, 14};
    static const unsigned char a[7] = {14, 17, 17, 31, 17, 17, 17};
    static const unsigned char b[7] = {30, 17, 17, 30, 17, 17, 30};
    static const unsigned char c1[7] = {14, 17, 16, 16, 16, 17, 14};
    static const unsigned char d[7] = {30, 17, 17, 17, 17, 17, 30};
    static const unsigned char e[7] = {31, 16, 16, 30, 16, 16, 31};
    static const unsigned char f[7] = {31, 16, 16, 30, 16, 16, 16};
    static const unsigned char g[7] = {14, 17, 16, 23, 17, 17, 15};
    static const unsigned char h[7] = {17, 17, 17, 31, 17, 17, 17};
    static const unsigned char i[7] = {14, 4, 4, 4, 4, 4, 14};
    static const unsigned char j[7] = {1, 1, 1, 1, 17, 17, 14};
    static const unsigned char k[7] = {17, 18, 20, 24, 20, 18, 17};
    static const unsigned char l[7] = {16, 16, 16, 16, 16, 16, 31};
    static const unsigned char m[7] = {17, 27, 21, 21, 17, 17, 17};
    static const unsigned char n[7] = {17, 17, 25, 21, 19, 17, 17};
    static const unsigned char o[7] = {14, 17, 17, 17, 17, 17, 14};
    static const unsigned char p[7] = {30, 17, 17, 30, 16, 16, 16};
    static const unsigned char q[7] = {14, 17, 17, 17, 21, 18, 13};
    static const unsigned char r[7] = {30, 17, 17, 30, 20, 18, 17};
    static const unsigned char s[7] = {15, 16, 16, 14, 1, 1, 30};
    static const unsigned char t[7] = {31, 4, 4, 4, 4, 4, 4};
    static const unsigned char u[7] = {17, 17, 17, 17, 17, 17, 14};
    static const unsigned char v[7] = {17, 17, 17, 17, 17, 10, 4};
    static const unsigned char w[7] = {17, 17, 17, 21, 21, 21, 10};
    static const unsigned char x[7] = {17, 17, 10, 4, 10, 17, 17};
    static const unsigned char y[7] = {17, 17, 10, 4, 4, 4, 4};
    static const unsigned char z[7] = {31, 1, 2, 4, 8, 16, 31};

    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }

    switch (c)
    {
    case ' ': return space;
    case '-': return dash;
    case '+': return plus;
    case '/': return slash;
    case ':': return colon;
    case '0': return zero;
    case 'A': return a;
    case 'B': return b;
    case 'C': return c1;
    case 'D': return d;
    case 'E': return e;
    case 'F': return f;
    case 'G': return g;
    case 'H': return h;
    case 'I': return i;
    case 'J': return j;
    case 'K': return k;
    case 'L': return l;
    case 'M': return m;
    case 'N': return n;
    case 'O': return o;
    case 'P': return p;
    case 'Q': return q;
    case 'R': return r;
    case 'S': return s;
    case 'T': return t;
    case 'U': return u;
    case 'V': return v;
    case 'W': return w;
    case 'X': return x;
    case 'Y': return y;
    case 'Z': return z;
    default: return space;
    }
}

static void draw_text(SDL_Renderer *renderer, int x, int y, const char *text, int scale)
{
    int index;

    for (index = 0; text[index] != '\0'; index++)
    {
        const unsigned char *rows = get_glyph_rows(text[index]);
        int row;

        for (row = 0; row < 7; row++)
        {
            int column;

            for (column = 0; column < 5; column++)
            {
                if ((rows[row] & (1 << (4 - column))) != 0)
                {
                    SDL_Rect pixel = {
                        x + index * 6 * scale + column * scale,
                        y + row * scale,
                        scale,
                        scale
                    };
                    SDL_RenderFillRect(renderer, &pixel);
                }
            }
        }
    }
}

static void draw_help_overlay(SDL_Renderer *renderer, int window_width, int window_height)
{
    SDL_Rect panel = {20, 20, window_width - 40, window_height - 40};
    const char *lines[] = {
        "H HELP",
        "ESC QUIT",
        "WHEEL OR PLUS/MINUS ZOOM",
        "LEFT DRAG OR ARROWS PAN",
        "0 R SPACE RESET",
        "F F11 FULLSCREEN",
        "N PAGEDOWN NEXT",
        "P PAGEUP PREVIOUS",
        "Q E ROTATE",
        "X Y FLIP",
        "S SLIDESHOW",
        "DROP FILE TO OPEN"
    };
    int line;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 190);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 240, 240, 240, 255);

    for (line = 0; line < (int)(sizeof(lines) / sizeof(lines[0])); line++)
    {
        draw_text(renderer, 36, 36 + line * 22, lines[line], 2);
    }
}

static void draw_status_bar(SDL_Renderer *renderer, int window_width, int window_height, ViewerState *state, ImageList *list, int slideshow_enabled)
{
    SDL_Rect bar = {0, window_height - STATUS_BAR_HEIGHT, window_width, STATUS_BAR_HEIGHT};
    char status_text[512];
    int zoom_percent = (int)(state->zoom * 100.0f);
    int angle = (int)state->angle;

    while (angle < 0)
    {
        angle += 360;
    }
    angle %= 360;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 170);
    SDL_RenderFillRect(renderer, &bar);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);

    snprintf(
        status_text,
        sizeof(status_text),
        "%s  %d/%d  %dx%d  %d PERCENT  ROT %d  %s",
        get_file_name_part(list->paths[list->current_index]),
        list->current_index + 1,
        list->count,
        state->image_width,
        state->image_height,
        zoom_percent,
        angle,
        slideshow_enabled ? "SLIDE ON" : "SLIDE OFF"
    );

    draw_text(renderer, 8, window_height - 24, status_text, 2);
}

static void render_image(SDL_Renderer *renderer, ViewerState *state, int window_width, int window_height, int show_help, ImageList *list, int slideshow_enabled)
{
    SDL_Rect destination;
    int view_width;
    int view_height;
    int available_height = window_height - STATUS_BAR_HEIGHT;
    int draw_width;
    int draw_height;

    if (available_height < 1)
    {
        available_height = 1;
    }

    get_view_dimensions(state, &view_width, &view_height);
    draw_width = (int)(view_width * state->zoom);
    draw_height = (int)(view_height * state->zoom);

    destination.w = draw_width;
    destination.h = draw_height;
    destination.x = (window_width - draw_width) / 2 + (int)state->offset_x;
    destination.y = (available_height - draw_height) / 2 + (int)state->offset_y;

    SDL_SetRenderDrawColor(renderer, 20, 20, 20, 255);
    SDL_RenderClear(renderer);
    SDL_RenderCopyEx(renderer, state->texture, NULL, &destination, state->angle, NULL, state->flip);
    if (list != NULL && list->count > 0)
    {
        draw_status_bar(renderer, window_width, window_height, state, list, slideshow_enabled);
    }
    if (show_help)
    {
        draw_help_overlay(renderer, window_width, window_height);
    }
    SDL_RenderPresent(renderer);
}

static void update_zoom(ViewerState *state, int window_width, int window_height, float zoom_factor)
{
    state->zoom *= zoom_factor;
    state->zoom = max_float(0.05f, min_float(state->zoom, 20.0f));
    clamp_offsets(state, window_width, window_height);
}

static void update_zoom_at_point(ViewerState *state, int window_width, int window_height, float zoom_factor, int mouse_x, int mouse_y)
{
    float old_zoom = state->zoom;
    float center_x = window_width / 2.0f;
    float center_y = window_height / 2.0f;
    float image_x = (mouse_x - center_x - state->offset_x) / old_zoom;
    float image_y = (mouse_y - center_y - state->offset_y) / old_zoom;

    state->zoom *= zoom_factor;
    state->zoom = max_float(0.05f, min_float(state->zoom, 20.0f));
    state->offset_x = mouse_x - center_x - image_x * state->zoom;
    state->offset_y = mouse_y - center_y - image_y * state->zoom;
    clamp_offsets(state, window_width, window_height);
}

static char *copy_string(const char *text)
{
    size_t length = strlen(text) + 1;
    char *copy = (char *)malloc(length);

    if (copy != NULL) {
        memcpy(copy, text, length);
    }

    return copy;
}

static int strings_equal_ignore_case(const char *left, const char *right)
{
    while (*left != '\0' && *right != '\0')
    {
        char a = *left;
        char b = *right;

        if (a >= 'A' && a <= 'Z') {
            a = (char)(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = (char)(b - 'A' + 'a');
        }
        if (a != b) {
            return 0;
        }

        left++;
        right++;
    }

    return (*left == '\0' && *right == '\0');
}

static const char *get_file_name_part(const char *path)
{
    const char *last_slash = strrchr(path, '/');
    const char *last_backslash = strrchr(path, '\\');
    const char *last_separator = last_slash;

    if (last_backslash != NULL && (last_separator == NULL || last_backslash > last_separator)) {
        last_separator = last_backslash;
    }

    if (last_separator == NULL) {
        return path;
    }

    return last_separator + 1;
}

static void get_directory_part(const char *path, char *buffer, size_t buffer_size)
{
    const char *file_name = get_file_name_part(path);
    size_t length = (size_t)(file_name - path);

    if (length == 0)
    {
        strncpy(buffer, ".", buffer_size - 1);
        buffer[buffer_size - 1] = '\0';
        return;
    }

    if (length >= buffer_size) {
        length = buffer_size - 1;
    }

    memcpy(buffer, path, length);
    buffer[length] = '\0';
}

static int has_image_extension(const char *name)
{
    const char *dot = strrchr(name, '.');

    if (dot == NULL) {
        return 0;
    }

    return strings_equal_ignore_case(dot, ".jpg")
        || strings_equal_ignore_case(dot, ".jpeg")
        || strings_equal_ignore_case(dot, ".png")
        || strings_equal_ignore_case(dot, ".bmp")
        || strings_equal_ignore_case(dot, ".gif");
}

static int compare_path_strings(const void *left, const void *right)
{
    const char *const *a = (const char *const *)left;
    const char *const *b = (const char *const *)right;
    return strcmp(*a, *b);
}

static void free_image_list(ImageList *list)
{
    int index;

    for (index = 0; index < list->count; index++)
    {
        free(list->paths[index]);
    }

    free(list->paths);
    list->paths = NULL;
    list->count = 0;
    list->current_index = 0;
}

static int load_image_list(ImageList *list, const char *selected_path)
{
    DIR *directory;
    struct dirent *entry;
    char directory_path[MAX_PATH_LEN];
    const char *selected_name = get_file_name_part(selected_path);

    list->paths = NULL;
    list->count = 0;
    list->current_index = 0;

    get_directory_part(selected_path, directory_path, sizeof(directory_path));
    directory = opendir(directory_path);
    if (directory == NULL)
    {
        return 0;
    }

    while ((entry = readdir(directory)) != NULL)
    {
        char full_path[MAX_PATH_LEN];
        char **new_paths;

        if (!has_image_extension(entry->d_name)) {
            continue;
        }

        snprintf(full_path, sizeof(full_path), "%s/%s", directory_path, entry->d_name);
        new_paths = (char **)realloc(list->paths, sizeof(char *) * (list->count + 1));
        if (new_paths == NULL)
        {
            closedir(directory);
            free_image_list(list);
            return 0;
        }

        list->paths = new_paths;
        list->paths[list->count] = copy_string(full_path);
        if (list->paths[list->count] == NULL)
        {
            closedir(directory);
            free_image_list(list);
            return 0;
        }
        list->count++;
    }

    closedir(directory);

    if (list->count == 0) {
        return 0;
    }

    qsort(list->paths, list->count, sizeof(char *), compare_path_strings);

    for (list->current_index = 0; list->current_index < list->count; list->current_index++)
    {
        if (strings_equal_ignore_case(get_file_name_part(list->paths[list->current_index]), selected_name))
        {
            return 1;
        }
    }

    list->current_index = 0;
    return 1;
}

static int load_current_image(SDL_Renderer *renderer, SDL_Window *window, ViewerState *state, ImageList *list)
{
    SDL_Surface *image_surface;
    char title[MAX_PATH_LEN + 32];
    int window_width;
    int window_height;

    image_surface = IMG_Load(list->paths[list->current_index]);
    if (image_surface == NULL)
    {
        fprintf(stderr, "IMG_Load failed: %s\n", IMG_GetError());
        return 0;
    }

    if (state->texture != NULL)
    {
        SDL_DestroyTexture(state->texture);
    }

    state->texture = SDL_CreateTextureFromSurface(renderer, image_surface);
    if (state->texture == NULL)
    {
        fprintf(stderr, "SDL_CreateTextureFromSurface failed: %s\n", SDL_GetError());
        SDL_FreeSurface(image_surface);
        return 0;
    }

    state->image_width = image_surface->w;
    state->image_height = image_surface->h;
    SDL_FreeSurface(image_surface);

    snprintf(title, sizeof(title), "Image Viewer - %s", get_file_name_part(list->paths[list->current_index]));
    SDL_SetWindowTitle(window, title);

    SDL_GetWindowSize(window, &window_width, &window_height);
    reset_view(state, window_width, window_height);
    render_image(renderer, state, window_width, window_height, 0, list, 0);
    printf("width: %d, height: %d\n", state->image_width, state->image_height);
    return 1;
}

static int load_path_into_viewer(SDL_Renderer *renderer, SDL_Window *window, ViewerState *state, ImageList *list, const char *path)
{
    free_image_list(list);
    if (!load_image_list(list, path))
    {
        fprintf(stderr, "Could not read image list for: %s\n", path);
        return 0;
    }

    return load_current_image(renderer, window, state, list);
}

int main(int argc, char *argv[]) // small change for Windows
{
    SDL_Window *pWindow = NULL;
    SDL_Renderer *pRenderer = NULL;
    SDL_Event event;
    SDL_DisplayMode display_mode;
    ViewerState state;
    ImageList image_list;
    int running = 1;
    int window_width;
    int window_height;
    int dragging = 0;
    int last_mouse_x = 0;
    int last_mouse_y = 0;
    int is_fullscreen = 0;
    int show_help = 0;
    int slideshow_enabled = 0;
    Uint32 slideshow_deadline = 0;

    if (argc < 2)
    {
        fprintf(stderr, "Usage: %s <image-file>\n", argv[0]);
        return 1;
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    if ((IMG_Init(IMG_INIT_JPG | IMG_INIT_PNG) & (IMG_INIT_JPG | IMG_INIT_PNG)) == 0)
    {
        fprintf(stderr, "IMG_Init failed: %s\n", IMG_GetError());
        SDL_Quit();
        return 1;
    }

    if (!load_image_list(&image_list, argv[1]))
    {
        fprintf(stderr, "Could not read image list for: %s\n", argv[1]);
        IMG_Quit();
        SDL_Quit();
        return 1;
    }

    state.texture = NULL;
    state.image_width = 800;
    state.image_height = 600;
    state.zoom = 1.0f;
    state.offset_x = 0.0f;
    state.offset_y = 0.0f;
    state.angle = 0.0;
    state.flip = SDL_FLIP_NONE;

    if (SDL_GetCurrentDisplayMode(0, &display_mode) != 0)
    {
        display_mode.w = state.image_width;
        display_mode.h = state.image_height;
    }

    window_width = get_initial_window_size(state.image_width, display_mode.w);
    window_height = get_initial_window_size(state.image_height, display_mode.h);

    pWindow = SDL_CreateWindow(
        "Image Viewer",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        window_width,
        window_height,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (pWindow == NULL)
    {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        free_image_list(&image_list);
        IMG_Quit();
        SDL_Quit();
        return 1;
    }

    pRenderer = SDL_CreateRenderer(pWindow, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (pRenderer == NULL)
    {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(pWindow);
        free_image_list(&image_list);
        IMG_Quit();
        SDL_Quit();
        return 1;
    }

    if (!load_current_image(pRenderer, pWindow, &state, &image_list))
    {
        SDL_DestroyRenderer(pRenderer);
        SDL_DestroyWindow(pWindow);
        free_image_list(&image_list);
        IMG_Quit();
        SDL_Quit();
        return 1;
    }

    while (running)
    {
        int has_event;
        Uint32 now = SDL_GetTicks();
        int timeout_ms = -1;

        if (slideshow_enabled)
        {
            if (now >= slideshow_deadline)
            {
                image_list.current_index = (image_list.current_index + 1) % image_list.count;
                dragging = 0;
                load_current_image(pRenderer, pWindow, &state, &image_list);
                SDL_GetWindowSize(pWindow, &window_width, &window_height);
                render_image(pRenderer, &state, window_width, window_height, show_help, &image_list, slideshow_enabled);
                slideshow_deadline = SDL_GetTicks() + 3000;
            }
            else
            {
                timeout_ms = (int)(slideshow_deadline - now);
            }
        }

        has_event = (timeout_ms < 0) ? SDL_WaitEvent(&event) : SDL_WaitEventTimeout(&event, timeout_ms);
        if (!has_event)
        {
            continue;
        }

        switch (event.type)
        {
        case SDL_QUIT:
            running = 0;
            break;

        case SDL_WINDOWEVENT:
            if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
            {
                window_width = event.window.data1;
                window_height = event.window.data2;
                clamp_offsets(&state, window_width, window_height);
                render_image(pRenderer, &state, window_width, window_height, show_help, &image_list, slideshow_enabled);
            }
            break;

        case SDL_MOUSEWHEEL:
            SDL_GetWindowSize(pWindow, &window_width, &window_height);
            if (event.wheel.y > 0)
            {
                update_zoom_at_point(&state, window_width, window_height, 1.1f, event.wheel.mouseX, event.wheel.mouseY);
            }
            else if (event.wheel.y < 0)
            {
                update_zoom_at_point(&state, window_width, window_height, 0.9f, event.wheel.mouseX, event.wheel.mouseY);
            }
            render_image(pRenderer, &state, window_width, window_height, show_help, &image_list, slideshow_enabled);
            break;

        case SDL_MOUSEBUTTONDOWN:
            if (event.button.button == SDL_BUTTON_LEFT)
            {
                dragging = 1;
                last_mouse_x = event.button.x;
                last_mouse_y = event.button.y;
            }
            break;

        case SDL_MOUSEBUTTONUP:
            if (event.button.button == SDL_BUTTON_LEFT)
            {
                dragging = 0;
            }
            break;

        case SDL_MOUSEMOTION:
            if (dragging)
            {
                SDL_GetWindowSize(pWindow, &window_width, &window_height);
                state.offset_x += (float)(event.motion.x - last_mouse_x);
                state.offset_y += (float)(event.motion.y - last_mouse_y);
                last_mouse_x = event.motion.x;
                last_mouse_y = event.motion.y;
                clamp_offsets(&state, window_width, window_height);
                render_image(pRenderer, &state, window_width, window_height, show_help, &image_list, slideshow_enabled);
            }
            break;

        case SDL_DROPFILE:
            if (event.drop.file != NULL)
            {
                dragging = 0;
                if (load_path_into_viewer(pRenderer, pWindow, &state, &image_list, event.drop.file))
                {
                    SDL_GetWindowSize(pWindow, &window_width, &window_height);
                    render_image(pRenderer, &state, window_width, window_height, show_help, &image_list, slideshow_enabled);
                }
                SDL_free(event.drop.file);
            }
            break;

        case SDL_KEYDOWN:
            SDL_GetWindowSize(pWindow, &window_width, &window_height);
            switch (event.key.keysym.sym)
            {
            case SDLK_ESCAPE:
                running = 0;
                break;

            case SDLK_0:
                reset_view(&state, window_width, window_height);
                break;

            case SDLK_h:
            case SDLK_SLASH:
                show_help = !show_help;
                break;

            case SDLK_r:
            case SDLK_SPACE:
                dragging = 0;
                reset_view(&state, window_width, window_height);
                break;

            case SDLK_f:
            case SDLK_F11:
                is_fullscreen = !is_fullscreen;
                SDL_SetWindowFullscreen(pWindow, is_fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                SDL_GetWindowSize(pWindow, &window_width, &window_height);
                clamp_offsets(&state, window_width, window_height);
                break;

            case SDLK_q:
                state.angle -= 90.0;
                break;

            case SDLK_e:
                state.angle += 90.0;
                break;

            case SDLK_x:
                if ((state.flip & SDL_FLIP_HORIZONTAL) != 0)
                {
                    state.flip = (SDL_RendererFlip)(state.flip & ~SDL_FLIP_HORIZONTAL);
                }
                else
                {
                    state.flip = (SDL_RendererFlip)(state.flip | SDL_FLIP_HORIZONTAL);
                }
                break;

            case SDLK_y:
                if ((state.flip & SDL_FLIP_VERTICAL) != 0)
                {
                    state.flip = (SDL_RendererFlip)(state.flip & ~SDL_FLIP_VERTICAL);
                }
                else
                {
                    state.flip = (SDL_RendererFlip)(state.flip | SDL_FLIP_VERTICAL);
                }
                break;

            case SDLK_s:
                slideshow_enabled = !slideshow_enabled;
                slideshow_deadline = SDL_GetTicks() + 3000;
                break;

            case SDLK_EQUALS:
            case SDLK_PLUS:
            case SDLK_KP_PLUS:
                update_zoom(&state, window_width, window_height, 1.1f);
                break;

            case SDLK_MINUS:
            case SDLK_KP_MINUS:
                update_zoom(&state, window_width, window_height, 0.9f);
                break;

            case SDLK_n:
            case SDLK_PAGEDOWN:
                image_list.current_index = (image_list.current_index + 1) % image_list.count;
                dragging = 0;
                load_current_image(pRenderer, pWindow, &state, &image_list);
                if (slideshow_enabled)
                {
                    slideshow_deadline = SDL_GetTicks() + 3000;
                }
                break;

            case SDLK_p:
            case SDLK_PAGEUP:
                image_list.current_index = (image_list.current_index + image_list.count - 1) % image_list.count;
                dragging = 0;
                load_current_image(pRenderer, pWindow, &state, &image_list);
                if (slideshow_enabled)
                {
                    slideshow_deadline = SDL_GetTicks() + 3000;
                }
                break;

            case SDLK_LEFT:
                state.offset_x += 25.0f;
                clamp_offsets(&state, window_width, window_height);
                break;

            case SDLK_RIGHT:
                state.offset_x -= 25.0f;
                clamp_offsets(&state, window_width, window_height);
                break;

            case SDLK_UP:
                state.offset_y += 25.0f;
                clamp_offsets(&state, window_width, window_height);
                break;

            case SDLK_DOWN:
                state.offset_y -= 25.0f;
                clamp_offsets(&state, window_width, window_height);
                break;

            default:
                break;
            }
            render_image(pRenderer, &state, window_width, window_height, show_help, &image_list, slideshow_enabled);
            break;

        default:
            break;
        }
    }

    SDL_DestroyTexture(state.texture);
    SDL_DestroyRenderer(pRenderer);
    SDL_DestroyWindow(pWindow);
    free_image_list(&image_list);
    IMG_Quit();
    SDL_Quit();
    return 0;
}
