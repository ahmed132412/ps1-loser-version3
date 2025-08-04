#include "gpu.hpp"
#include <cstdio>
#include <cstring>
#include <algorithm>

GPU::GPU() : vram(VRAM_SIZE, 0), last_dirty_line(-1) {}

GPU::~GPU() {
    destroy();
}

void GPU::init() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        printf("SDL_Init failed: %s\n", SDL_GetError());
        exit(1);
    }

    window = SDL_CreateWindow(
        "PS1 VRAM Viewer - Full VRAM",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        VRAM_WIDTH * DISPLAY_SCALE,
        VRAM_HEIGHT * DISPLAY_SCALE,
        SDL_WINDOW_SHOWN
    );

    if (!window) {
        printf("SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        exit(1);
    }

    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) {
        printf("SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        exit(1);
    }

    texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGB888,
        SDL_TEXTUREACCESS_STREAMING,
        VRAM_WIDTH,
        VRAM_HEIGHT
    );

    if (!texture) {
        printf("SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        exit(1);
    }

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderPresent(renderer);

    gp0_cmd_length = 0;
    gp0_expected = 0;
    gpu_status = 0x14802000;
    dirty_lines.resize(VRAM_HEIGHT, false);
}

void GPU::destroy() {
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
}

void GPU::convert_pixel(uint16_t vram_pixel, uint8_t& r, uint8_t& g, uint8_t& b) const {
    r = (vram_pixel & 0x1F) << 3;
    g = ((vram_pixel >> 5) & 0x1F) << 3;
    b = ((vram_pixel >> 10) & 0x1F) << 3;
}

void GPU::mark_all_dirty() {
    std::fill(dirty_lines.begin(), dirty_lines.end(), true);
    last_dirty_line = VRAM_HEIGHT - 1;
}

void GPU::draw_1x1_untextured_rectangle(uint32_t command, uint32_t parameter) {
    uint8_t r, g, b;
    convert_pixel(command & 0x7FFF, r, g, b);

    uint16_t x = parameter & 0x3FF;
    uint16_t y = (parameter >> 16) & 0x1FF;

    if (x >= VRAM_WIDTH || y >= VRAM_HEIGHT) return;

    vram[y * VRAM_WIDTH + x] = (b << 10) | (g << 5) | r;
    dirty_lines[y] = true;
    last_dirty_line = std::max(last_dirty_line, static_cast<int>(y));
}

void GPU::execute_gp0_command() {
    uint32_t cmd = gp0_cmd_buffer[0];
    uint8_t opcode = cmd >> 24;

    switch (opcode) {
        case 0x28: // 1x1 untextured rectangle
            draw_1x1_untextured_rectangle(gp0_cmd_buffer[0], gp0_cmd_buffer[1]);
            break;
        default:
            printf("[GPU] Unhandled GP0 opcode: 0x%02X\n", opcode);
            break;
    }
    gp0_cmd_length = 0;
}

void GPU::gp0_write(uint32_t value) {
    if (gp0_cmd_length == 0) {
        uint8_t op = value >> 24;
        gp0_expected = (op == 0x28) ? 2 : 1;
    }

    gp0_cmd_buffer[gp0_cmd_length++] = value;

    if (gp0_cmd_length >= gp0_expected) {
        execute_gp0_command();
    }
}

void GPU::gp1_write(uint32_t value) {
    switch (value >> 24) {
        case 0x00: // Reset GPU
            gp0_cmd_length = 0;
            std::fill(gp0_cmd_buffer.begin(), gp0_cmd_buffer.end(), 0);
            std::fill(vram.begin(), vram.end(), 0);
            gpu_status = 0x14802000;
            mark_all_dirty();
            break;
        case 0x01: // Clear FIFO
            gp0_cmd_length = 0;
            break;
        case 0x02: // Acknowledge IRQ
            gpu_status &= ~0x00000800;
            break;
        default:
            printf("[GPU] Unhandled GP1 command: 0x%02X\n", value >> 24);
            break;
    }
}

uint32_t GPU::gp0_read() const {
    return 0;
}

uint32_t GPU::gp1_read() const {
    return gpu_status;
}

void GPU::step() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            destroy();
            exit(0);
        }
    }

    if (last_dirty_line >= 0) {
        void* pixels;
        int pitch;
        SDL_LockTexture(texture, nullptr, &pixels, &pitch);

        for (int y = 0; y <= last_dirty_line; y++) {
            if (dirty_lines[y]) {
                uint32_t* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(pixels) + y * pitch);
                for (int x = 0; x < VRAM_WIDTH; x++) {
                    uint8_t r, g, b;
                    convert_pixel(vram[y * VRAM_WIDTH + x], r, g, b);
                    row[x] = 0xFF000000 | (b << 16) | (g << 8) | r;
                }
                dirty_lines[y] = false;
            }
        }
        
        SDL_UnlockTexture(texture);
        last_dirty_line = -1;

        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    }

    SDL_Delay(16); // ~60 FPS
}