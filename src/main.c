#include <stdint.h>

// ═════════════════════════════════════════
// REGISTER ADDRESSES
// ═════════════════════════════════════════
#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830)
#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810)

// ═════════════════════════════════════════
// MACROS
// ═════════════════════════════════════════
#define LED_ON()          (GPIOA_BSRR = (1 << 5))
#define LED_OFF()         (GPIOA_BSRR = (1 << 21))
#define BUTTON_PRESSED()  ((GPIOC_IDR & (1 << 13)) == 0)

// ═════════════════════════════════════════
// PHASE DEFINITIONS
// ═════════════════════════════════════════
#define PHASE_COUNTING    0
#define PHASE_DISPLAYING  1

// ═════════════════════════════════════════
// TIMING CONSTANTS
// ═════════════════════════════════════════
#define COUNTING_TIMEOUT_MS   2000   // 2 seconds without press → display
#define MAX_COUNT             9      // Maximum count value
#define QUICK_FLASH_MS        80     // Feedback flash duration
#define DISPLAY_ON_MS         400    // "One count" blink ON time
#define DISPLAY_OFF_MS        400    // "One count" blink OFF time
#define DISPLAY_PAUSE_MS      1500   // Pause between display cycles

// ═════════════════════════════════════════
// GLOBAL VARIABLES
// ═════════════════════════════════════════
uint8_t  current_phase = PHASE_COUNTING;
uint8_t  press_count = 0;
uint32_t time_since_last_press = 0;

// ═════════════════════════════════════════
// HELPER FUNCTIONS
// ═════════════════════════════════════════

// Approximate delay in milliseconds
void delay_ms(uint32_t ms) {
    volatile uint32_t count = ms * 4000;
    while (count--);
}

// Initialize GPIO for LED and Button
void system_init(void) {
    // Enable clocks for both GPIO ports
    RCC_AHB1ENR |= (1 << 0);   // GPIOA (LED)
    RCC_AHB1ENR |= (1 << 2);   // GPIOC (Button)
    
    // Configure PA5 as Output
    GPIOA_MODER &= ~(3 << 10);
    GPIOA_MODER |=  (1 << 10);
}

// Detect a new button press (with debouncing + edge detection)
// Returns 1 if button was just pressed, 0 otherwise
uint8_t button_pressed_now(void) {
    static uint8_t last_state = 1;
    uint8_t current = BUTTON_PRESSED() ? 0 : 1;
    uint8_t new_press = 0;
    
    if (last_state == 1 && current == 0) {
        delay_ms(20);   // Debounce
        if (BUTTON_PRESSED()) {
            new_press = 1;
        }
    }
    
    last_state = current;
    return new_press;
}

// Quick feedback flash (short LED pulse)
void feedback_flash(void) {
    LED_ON();
    delay_ms(QUICK_FLASH_MS);
    LED_OFF();
    delay_ms(QUICK_FLASH_MS);
}

// Display the count with slow blinks
// Returns 1 if button was pressed during display, 0 otherwise
uint8_t display_count(uint8_t count) {
    if (count == 0) {
        // Special case: no count means just one quick blip
        for (uint16_t i = 0; i < 200; i++) {
            delay_ms(10);
            if (button_pressed_now()) return 1;
        }
        return 0;
    }
    
    // Blink the count
    for (uint8_t i = 0; i < count; i++) {
        LED_ON();
        // Split delay to check button
        for (uint8_t j = 0; j < 40; j++) {
            delay_ms(10);
            if (button_pressed_now()) return 1;
        }
        
        LED_OFF();
        // Split delay to check button
        for (uint8_t j = 0; j < 40; j++) {
            delay_ms(10);
            if (button_pressed_now()) return 1;
        }
    }
    
    // Long pause before next display cycle
    for (uint16_t i = 0; i < 150; i++) {
        delay_ms(10);
        if (button_pressed_now()) return 1;
    }
    
    return 0;
}

// ═════════════════════════════════════════
// PHASE HANDLERS
// ═════════════════════════════════════════

// COUNTING PHASE: Count button presses with timeout
void handle_counting_phase(void) {
    // If button pressed, count it and give feedback
    if (button_pressed_now()) {
        if (press_count < MAX_COUNT) {
            press_count++;
        }
        feedback_flash();
        time_since_last_press = 0;   // Reset timeout counter
        return;
    }
    
    // No press: increment timeout counter
    delay_ms(10);
    time_since_last_press += 10;
    
    // If we've been waiting long enough AND user pressed at least once
    if (time_since_last_press >= COUNTING_TIMEOUT_MS && press_count > 0) {
        current_phase = PHASE_DISPLAYING;
        time_since_last_press = 0;
        
        // Short pause before display starts
        delay_ms(500);
    }
}

// DISPLAYING PHASE: Show count via slow blinks
void handle_displaying_phase(void) {
    // Show the count
    uint8_t interrupted = display_count(press_count);
    
    if (interrupted) {
        // User pressed button → reset and go back to counting
        press_count = 1;         // First press already counted
        feedback_flash();
        current_phase = PHASE_COUNTING;
        time_since_last_press = 0;
    }
}

// ═════════════════════════════════════════
// MAIN PROGRAM
// ═════════════════════════════════════════
int main(void) {
    system_init();
    
    while (1) {
        switch (current_phase) {
            case PHASE_COUNTING:
                handle_counting_phase();
                break;
                
            case PHASE_DISPLAYING:
                handle_displaying_phase();
                break;
        }
    }
}
