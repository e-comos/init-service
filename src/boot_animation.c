#include "../include/boot_animation.h"
#include "../include/boot_themes.h"
#include "../include/syscalls.h"

#define MSG_VGA_CLEAR       2
#define MSG_VGA_WRITE_CELLS 3

static uint16_t write_payload[2 + SCREEN_WIDTH];
static int display_error;
static uint32_t display_pid;

static void write_cells(int x, int y, const uint16_t* cells, int count) {
    if (display_error || x < 0 || x >= SCREEN_WIDTH ||
        y < 0 || y >= SCREEN_HEIGHT || count < 0 ||
        count > SCREEN_WIDTH - x)
        return;

    write_payload[0] = (uint16_t)x;
    write_payload[1] = (uint16_t)y;
    for (int i = 0; i < count; i++)
        write_payload[i + 2] = cells[i];

    if (ipc_send_msg_msg(MSG_VGA_WRITE_CELLS, 0, display_pid,
                         (uint32_t)((count + 2) * sizeof(uint16_t)),
                         write_payload) != 0)
        display_error = -1;
}

// Manual delay without system calls
void manual_delay(uint32_t count) {
    for (volatile uint32_t i = 0; i < count * 50000; i++);
}

// String length helper
int string_length(const char* str) {
    int len = 0;
    while (str[len]) len++;
    return len;
}

// Clear screen with black background
void clear_screen(void) {
    if (!display_error &&
        ipc_send_msg_msg(MSG_VGA_CLEAR, 0, display_pid, 0, 0) != 0)
        display_error = -1;
}

// Print text centered on screen
void print_centered(const char* text, int row, uint8_t color) {
    int len = string_length(text);
    if (row < 0 || row >= SCREEN_HEIGHT || len <= 0)
        return;
    if (len > SCREEN_WIDTH)
        len = SCREEN_WIDTH;
    int start_col = (SCREEN_WIDTH - len) / 2;
    uint16_t cells[SCREEN_WIDTH];
    for (int i = 0; i < len; i++)
        cells[i] = (uint16_t)(((uint16_t)color << 8) | (uint8_t)text[i]);
    write_cells(start_col, row, cells, len);
}

// Delay that also yields the CPU so other threads can run
void delay(uint32_t ms) {
    manual_delay(ms);

    /* Busy-waiting alone never lets the VGA driver run: the kernel has no
     * time-slice preemption and ipc_send() only marks the receiver READY
     * without switching to it.  Without this yield the driver's 16-slot IPC
     * queue fills up around the 17th message and every later
     * ipc_send_msg_msg() fails, killing the animation halfway through. */
    thread_yield();
}

// Draw animated progress dots
void draw_progress_dots(int frame) {
    int dot_count = 10;
    uint16_t cells[31];
    const int rows[] = {14, 15, 16};
    const int offsets[] = {0, 3, 6};
    const uint8_t active_colors[] = {
        COLOR_LIGHT_BLUE, COLOR_LIGHT_CYAN, COLOR_LIGHT_BLUE
    };

    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 31; col++)
            cells[col] = (uint16_t)((COLOR_BLACK << 8) | ' ');
        for (int i = 0; i < dot_count; i++) {
            uint8_t color = (i < (frame + offsets[row]) % (dot_count + 3))
                                ? active_colors[row]
                                : COLOR_DARK_GREY;
            uint8_t glyph = color == COLOR_DARK_GREY ? 0xFA : 0xF9;
            cells[5 + i * 2] =
                (uint16_t)(((uint16_t)color << 8) | glyph);
        }
        write_cells(25, rows[row], cells, 31);
    }
}

// Draw Whistler-style color bar
void draw_color_bar(int frame) {
    int bar_width = 20;
    int start_col = (SCREEN_WIDTH - bar_width) / 2;
    int segment_width = 4;
    int colors[] = {COLOR_RED, COLOR_GREEN, COLOR_BLUE, COLOR_YELLOW, COLOR_MAGENTA};
    uint16_t cells[20];
    for (int i = 0; i < bar_width; i++)
        cells[i] = (uint16_t)((COLOR_BLACK << 8) | ' ');

    for (int i = 0; i < 5; i++) {
        int progress = (frame - i * 2) % (segment_width + 3);
        for (int j = 0; j < segment_width && j < progress; j++) {
            int col = i * segment_width + j;
            cells[col] = (uint16_t)(((uint16_t)colors[i] << 8) | 0xDB);
        }
    }
    write_cells(start_col, 16, cells, bar_width);
}

// Dots theme animation
void show_dots_animation(void) {
    clear_screen();
    
    print_centered("E-comOS", 8, COLOR_WHITE);
    delay(800);
    print_centered("Microkernel Operating System", 10, COLOR_LIGHT_GREY);
    delay(1000);
    
    for (int frame = 0; frame < 50; frame++) {
        draw_progress_dots(frame);
        delay(120);
    }
    
    print_centered("Beta 1 Release", 19, COLOR_LIGHT_GREY);
    print_centered("(c) E-comOS Microkernel Project", 21, COLOR_DARK_GREY);
    
    delay(2000);
    clear_screen();
}

// Whistler theme animation
void show_whistler_animation(void) {
    clear_screen();
    
    print_centered("E-comOS", 10, COLOR_WHITE);
    delay(800);
    print_centered("Microkernel Operating System", 12, COLOR_LIGHT_GREY);
    delay(1000);
    
    for (int frame = 0; frame < 60; frame++) {
        draw_color_bar(frame);
        delay(100);
    }
    
    print_centered("Version 0.0.1", 20, COLOR_LIGHT_GREY);
    print_centered("(c) Saladin5101", 22, COLOR_DARK_GREY);
    
    delay(2000);
    clear_screen();
}

// Theme selector
void show_boot_animation_theme(int theme) {
    if (theme == THEME_WHISTLER) {
        show_whistler_animation();
    } else {
        show_dots_animation();
    }
}

// Default animation (backwards compatibility)
int show_boot_animation(uint32_t target_display_pid) {
    if (target_display_pid == 0)
        return -1;

    display_error = 0;
    display_pid = target_display_pid;
    show_boot_animation_theme(THEME_WHISTLER);
    return display_error;
}