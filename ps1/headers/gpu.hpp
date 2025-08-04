#pragma once
#include <cstdint>
#include <vector>
#include <SDL2/SDL.h>
#include <array>
#include <algorithm> 
class GPU {
public:
    // Constants
    static constexpr int VRAM_WIDTH = 1024;
    static constexpr int VRAM_HEIGHT = 512;
    static constexpr int DISPLAY_SCALE = 2;
    static constexpr size_t VRAM_SIZE = VRAM_WIDTH * VRAM_HEIGHT;

    GPU();
    ~GPU();

    // Delete copy/move semantics
    GPU(const GPU&) = delete;
    GPU& operator=(const GPU&) = delete;
    GPU(GPU&&) = delete;
    GPU& operator=(GPU&&) = delete;

    // Core functions
    void init();
    void destroy();
    void step();

    // GPU Port operations
    void gp0_write(uint32_t value);
    void gp1_write(uint32_t value);
    uint32_t gp0_read() const;
    uint32_t gp1_read() const;

private:
    // VRAM management
    std::vector<uint16_t> vram;
    std::vector<bool> dirty_lines;
    int last_dirty_line = 0;

    // Command processing
    static constexpr size_t GP0_CMD_BUFFER_SIZE = 16;
    std::array<uint32_t, GP0_CMD_BUFFER_SIZE> gp0_cmd_buffer;
    size_t gp0_cmd_length = 0;
    size_t gp0_expected = 0;

    // GPU state
    uint32_t gpu_status = 0x14802000;

    // SDL resources
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;

    // Internal functions
    void execute_gp0_command();
    void draw_1x1_untextured_rectangle(uint32_t command, uint32_t parameter);
    void render_full_vram();
    void convert_pixel(uint16_t vram_pixel, uint8_t& r, uint8_t& g, uint8_t& b) const;
};