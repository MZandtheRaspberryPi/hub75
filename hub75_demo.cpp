#include "pico/stdlib.h"
#include "pico/multicore.h"

// Pico W devices use a GPIO on the WIFI chip for the LED,
// so when building for Pico W, CYW43_WL_GPIO_LED_PIN will be defined
#ifdef CYW43_WL_GPIO_LED_PIN
#include "pico/cyw43_arch.h"
#endif

#include "hub75.hpp"
#include "fractal_tree.hpp"

// Panel/pin/color/rotation configuration - see include/hub75.hpp for field docs.
// Matches a single generic 64x64 panel wired to GPIO 0-13.
constexpr Hub75Config panel_cfg{
    .panel = {
        .matrix_panel_width = 64,                 // your matrix panel width
        .matrix_panel_height = 64,                // your matrix panel height
        .chain_rows = 1,                          // number of chain rows stacked vertically (rows)
        .chain_cols = 1,                          // number of panels chained left-to-right in a single chain row (columns)
        .panel_class = PanelClass::HUB75,         // it's a HUB75 panel not a PWM panel
        .chain_mode = Hub75ChainMode::SERPENTINE, // default is serpentine (U-Turn with compensation for 180° rotation)
        .panel_kind = RowMapping::Standard,       // how to map the rgb888 buffer onto the panel
        .address_type = RowAddressing::Binary,    // row addressing via address pins
        .scan_mode = 32,                          // 0: try to automatically deduce scan_mode - <value>: take value as scan_mode
        .panel_chip = Hub75PanelChip::GENERIC,    // mainly used for initialisation sequence but also for panel specific characteristics
        .inverted_stb = false,                    // inverted pin signal for strobe (latch) pin
        .sm_clockdiv_factor = 2.0f,               // the driver is fast - to prevent flicker or ghosting it might be worth a try to reduce state machine speed
        .base_latch_ns = 120,                     // wait time in nano-seconds to stabilise latch
        .base_addr_ns = 200,                      // wait time in nano-seconds to stabilise row addressing
        .panel_gain = 100                         // gain percentage - at the moment for ICND2153 and FM6363 panels only
    },
    .screen = {
        .rotation = Hub75Rotation::DEG_0, // display rotation (DEG_0, DEG_90, DEG_180 or DEG_270)
    },
    .pins = {
        .data_base_pin = 0,   // base GPIO pin (aka start index) of R0, G0, B0, R1, G1, B1 GPIO pins
        .data_n_pins = 6,     // number (count) of colour pins (usually 6: R0, G0, B0, R1, G1, B1)
        .rowsel_base_pin = 6, // base GPIO row select pin (aka start index) of A, B (, C, D. E) GPIO pins
        .rowsel_n_pins = 5,   // row select pin count
        .clk_pin = 11,        // GPIO pin for CLK
        .strobe_pin = 12,     // GPIO pin for STROBE (LATCH)
        .oen_pin = 13,        // GPIO for OE pin (GCKL for PWM panel class)
    },
    .color = {
        .bitplanes = 10,               // number (count) of bit-planes
        .separate_cie_channels = true, // use separate CIE channels for improved colour representation - needs more memory
        .balanced_light_output = true, // improves image quality but needs some more memory - ignored for PWM panels
        .swap_rb_pins = false,         // swap red and blue pins in software
        .ccm_rg_shift = 6,             // CCM Cross-channel mixing - mix ~1.6% green into the red channel
        .ccm_gb_shift = 7,             // CCM Cross-channel mixing - mix ~0.8% blue into the green channel
    },
    .frame_rate_debug = false, // for testing and debugging purpose only: output frame rate information (printf) e.g. in VS Code monitor
};

using Panel = Hub75Driver<panel_cfg>;

// Large fixed-size buffers - must have static storage duration, not live on the stack.
static Panel driver;

// Perform initialisation
int pico_led_init(void)
{
#if defined(PICO_DEFAULT_LED_PIN)
    // A device like Pico that uses a GPIO for the LED will define PICO_DEFAULT_LED_PIN
    // so we can use normal GPIO functionality to turn the led on and off
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    return PICO_OK;
#elif defined(CYW43_WL_GPIO_LED_PIN)
    // For Pico W devices we need to initialise the driver etc
    return cyw43_arch_init();
#else
    return PICO_OK;
#endif
}

// Turn the led on or off
void pico_set_led(bool led_on)
{
#if defined(PICO_DEFAULT_LED_PIN)
    // Just set the GPIO on or off
    gpio_put(PICO_DEFAULT_LED_PIN, led_on);
#elif defined(CYW43_WL_GPIO_LED_PIN)
    // Ask the wifi "driver" to set the GPIO on or off
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
#endif
}

// Pico - please, blink LED when program starts
int led_init(void)
{
    int rc = pico_led_init(); // Initialize the LED
    hard_assert(rc == PICO_OK);

    for (int i = 0; i < 8; i++)
    {
        pico_set_led(true);
        sleep_ms(250); // Wait 250ms
        pico_set_led(false);
        sleep_ms(250); // Wait 250ms
    }
    return PICO_OK;
}


/**
 * @brief Secondary core entry point.
 *
 * Initializes and starts the HUB75 driver on core 1.
 */
void core1_entry()
{
    driver.create();
    driver.start();

    multicore_fifo_push_blocking(1); // tell core 0 the driver is ready

    // KEEP CORE 1 ALIVE — without this, Core 1's NVIC is torn down and DMA_IRQ_1 stops firing
    //
    // Add your additional tasks for core1 here
    while (true)
    {
        tight_loop_contents();
    }
}

void initialize()
{
    // Set system clock to 266MHz - just to show that it is possible to drive the HUB75 panel with a high clock speed
    set_sys_clock_khz(250000, true);

    stdio_init_all(); // Initialize Pico SDK

    led_init(); // Initialize LED - blinking at program start

    if constexpr (HUB75_MULTICORE)
    {
        // Run hub75 driver on core1
        multicore_reset_core1();             // Reset core 1
        multicore_launch_core1(core1_entry); // Launch core 1 entry function - the Hub75 driver is doing its job there
        multicore_fifo_pop_blocking();       // wait until the driver is running
    }
    else
    {
        // Run hub75 on core0 - the Hub75 driver is doing its job here
        driver.create();
        driver.start();
    }
}

int main()
{
    initialize();

    // Create bouncing balls using pico_graphics functionality
    static FractalTree<Panel::SCREEN_WIDTH, Panel::SCREEN_HEIGHT,  6> fractal_tree(M_PI/5, 0.3, 0.8);

    // The Hub75 driver is constantly running on core 1 with a frequency usually much higher than 200Hz.
    // CPU load (on core 1) is low due to DMA and PIO usage.
    // The animated examples are updated at 100Hz.
    const float fps = 60.0f;
    const float frame_delay_ms = 1000.0f / fps;

    // set basis brightness of matrix panel
    driver.setBasisBrightness(8);

    // set full brightness of panel
    float intensity = 1.0f;
    driver.setIntensity(intensity);

    float step = -0.005f;

    absolute_time_t next_frame = make_timeout_time_ms((uint32_t)frame_delay_ms);

    while (true)
    {
        driver.update(&fractal_tree);
        sleep_until(next_frame);
        next_frame = delayed_by_ms(next_frame, (uint32_t)frame_delay_ms);
    }
}