// sim.cpp
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>

#include <vector>
#include <random>
#include <cstdint>
#include <iostream>
#include <algorithm>

struct Character {
    int x = 0, y = 0;
};

struct World {
    int W = 1000;
    int H = 1000;
    std::vector<std::uint8_t> tiles; // 0 empty, 1 occupied
};

struct SdlCtx {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
};

static inline std::size_t idx(int x, int y, int W) {
    return (std::size_t)y * (std::size_t)W + (std::size_t)x;
}

static bool init_sdl(SdlCtx& sdl, int windowW, int windowH, int texW, int texH) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return false;
    }

    sdl.window = SDL_CreateWindow(
        "Grid Sim (SDL2) - Enter quits",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        windowW, windowH,
        SDL_WINDOW_SHOWN
    );
    if (!sdl.window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        return false;
    }

    sdl.renderer = SDL_CreateRenderer(
        sdl.window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!sdl.renderer) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << "\n";
        return false;
    }

    sdl.texture = SDL_CreateTexture(
        sdl.renderer,
        SDL_PIXELFORMAT_RGBA8888,
        SDL_TEXTUREACCESS_STREAMING,
        texW, texH
    );
    if (!sdl.texture) {
        std::cerr << "SDL_CreateTexture failed: " << SDL_GetError() << "\n";
        return false;
    }

    return true;
}

static void shutdown_sdl(SdlCtx& sdl) {
    if (sdl.texture) SDL_DestroyTexture(sdl.texture);
    if (sdl.renderer) SDL_DestroyRenderer(sdl.renderer);
    if (sdl.window) SDL_DestroyWindow(sdl.window);
    SDL_Quit();
    sdl = {};
}

static bool handle_events() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) return false;
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_RETURN) return false;
    }
    return true;
}

static void spawn_characters(std::vector<Character>& chars, int count, int W, int H, std::mt19937& rng) {
    std::uniform_int_distribution<int> xdist(0, W - 1);
    std::uniform_int_distribution<int> ydist(0, H - 1);

    chars.clear();
    chars.reserve(count);
    for (int i = 0; i < count; ++i) {
        chars.push_back({xdist(rng), ydist(rng)});
    }
}

static void update_sim(World& world, std::vector<Character>& chars, std::mt19937& rng) {
    // Simple approach for now: clear occupancy each tick
    std::fill(world.tiles.begin(), world.tiles.end(), 0);

    std::uniform_int_distribution<int> stepdist(-1, 1);

    for (auto& c : chars) {
        int nx = c.x + stepdist(rng);
        int ny = c.y + stepdist(rng);

        nx = std::clamp(nx, 0, world.W - 1);
        ny = std::clamp(ny, 0, world.H - 1);

        c.x = nx;
        c.y = ny;

        world.tiles[idx(c.x, c.y, world.W)] = 1;
    }
}

static void build_pixels(const World& world, const std::vector<Character>& chars, std::vector<std::uint32_t>& pixels) {
    // Use SDL mapping so we don't depend on endianness assumptions.
    SDL_PixelFormat* fmt = SDL_AllocFormat(SDL_PIXELFORMAT_RGBA8888);
    const std::uint32_t BLACK = SDL_MapRGBA(fmt, 0, 0, 0, 255);
    const std::uint32_t WHITE = SDL_MapRGBA(fmt, 240, 240, 240, 255);
    const std::uint32_t RED   = SDL_MapRGBA(fmt, 255, 0, 0, 255);
    SDL_FreeFormat(fmt);

    // tiles -> pixels
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        pixels[i] = (world.tiles[i] ? WHITE : BLACK);
    }

    // Highlight one agent so you can track something.
    if (!chars.empty()) {
        pixels[idx(chars[0].x, chars[0].y, world.W)] = RED;
    }
}

static void render_frame(SdlCtx& sdl, int W, int H, const std::vector<std::uint32_t>& pixels) {
    SDL_UpdateTexture(sdl.texture, nullptr, pixels.data(), W * (int)sizeof(std::uint32_t));
    SDL_RenderClear(sdl.renderer);
    SDL_RenderCopy(sdl.renderer, sdl.texture, nullptr, nullptr); // scale to window
    SDL_RenderPresent(sdl.renderer);
}

int main() {
    constexpr int W = 1000;
    constexpr int H = 1000;
    const int windowW = 1000;
    const int windowH = 1000;

    World world;
    world.W = W;
    world.H = H;
    world.tiles.assign((std::size_t)W * (std::size_t)H, 0);

    std::vector<std::uint32_t> pixels((std::size_t)W * (std::size_t)H, 0);

    std::random_device rd;
    std::mt19937 rng(rd());

    std::vector<Character> chars;
    const int NUM_CHARS = 20000;
    spawn_characters(chars, NUM_CHARS, W, H, rng);

    SdlCtx sdl;
    if (!init_sdl(sdl, windowW, windowH, W, H)) {
        shutdown_sdl(sdl);
        return 1;
    }

    bool running = true;
    std::uint64_t tick = 0;

    while (running) {
        running = handle_events();
        if (!running) break;

        update_sim(world, chars, rng);
        build_pixels(world, chars, pixels);
        render_frame(sdl, W, H, pixels);

        ++tick;
        if ((tick % 300) == 0) {
            std::cout << "Tick " << tick << " | chars=" << chars.size() << "\n";
        }
    }

    shutdown_sdl(sdl);
    return 0;
}
