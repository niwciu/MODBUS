#pragma once

// This host test exercises init only. Each driver owns its interrupt handlers.
#define ISR(vector) static inline void vector(void)
