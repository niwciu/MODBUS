#pragma once

// Each simulated AVR port owns its interrupt handlers.
#define ISR(vector) static inline void vector(void)
