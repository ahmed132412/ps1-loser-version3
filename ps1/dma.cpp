#include <iostream>
#include <cstdint>
#include "headers/dma.hpp"
#include "headers/memory.hpp"

using u8  = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;

// Constants for memory limits and DMA
constexpr u32 RAM_START       = 0x00100000;
constexpr u32 RAM_END         = 0x001FFFFC;
constexpr u32 DMA_END_MARKER  = 0xFFFFFF;
constexpr u32 MAX_CHANNELS    = 7;

void DMA::set_control(u32 val) {
    DMA::control = val;
}

void DMA::run_channel(u32 channel, Memory* mem) {
    if (channel >= MAX_CHANNELS) {
        printf("Invalid DMA channel: %u\n", channel);
        return;
    }

    auto& ch = channels[channel];

    if (!ch.enable) return;

    if (ch.sync == Sync::Request && !ch.trigger) return;

    if (channel == 6) {
        // Channel 6: Reverse Copy Mode (example: OTC)
        u32 addr  = ch.base & 0x00FFFFFF;
        u32 words = (ch.block_control & 0xFFFF) ? (ch.block_control & 0xFFFF) : 0x10000;

        // Safety check
        if (addr < words * 4 || addr > RAM_END) {
            printf("Invalid memory range for DMA channel 6\n");
            return;
        }

        for (u32 i = 0; i < words; i++) {
            u32 target_addr = addr - i * 4;

            if (target_addr < RAM_START || target_addr > RAM_END) {
                printf("Aborting DMA channel 6: address out of bounds\n");
                break;
            }

            u32 value = (i == words - 1) ? DMA_END_MARKER : (target_addr - 4);
            mem->write_u32(target_addr, value);
        }

    } else if (channel == 2 && ch.sync == Sync::LinkedList) {
        // Channel 2: Linked List Mode (GPU DMA)
        u32 addr = ch.base & 0x001FFFFC;

        while (true) {
            if (addr < RAM_START || addr > RAM_END) {
                printf("DMA channel 2: invalid base address 0x%08X\n", addr);
                break;
            }

            if ((addr + 4) > RAM_END) {
                printf("DMA channel 2: header out of bounds at 0x%08X\n", addr);
                break;
            }

            u32 header = mem->read_u32(addr);
            u32 cot = (header >> 24) & 0xFF;
            u32 next_addr = header & 0x001FFFFC;

            if (cot > 0x100 || (addr + 4 + cot * 4) > 0x00200000) {
                printf("DMA channel 2: invalid command count or memory range\n");
                break;
            }

            for (u32 i = 0; i < cot; i++) {
                u32 cmd_addr = addr + 4 + i * 4;

                if (cmd_addr > RAM_END) {
                    printf("DMA channel 2: command address out of bounds\n");
                    break;
                }

                u32 command = mem->read_u32(cmd_addr);
                printf("GPU Command: 0x%08X\n", command); // Placeholder for actual GPU interaction
            }

            if (next_addr == DMA_END_MARKER || next_addr == 0x1FFFFF) {
                break;
            }

            addr = next_addr;
        }

    } else {
        printf("DMA channel %u not implemented yet\n", channel);
        return;
    }

    // Only disable after successful operation
    ch.enable = false;
    ch.trigger = false;
}
