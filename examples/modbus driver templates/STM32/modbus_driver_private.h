/**
 * @file modbus_driver_private.h
 * @brief STM32 Modbus RTU driver.
 */
#pragma once

#include "modbus_driver_interface.h"
#include <modbus_driver_config.h>

// The two ports in a bridge have independent callbacks and transmit state.
#define modbus_tx_claim MODBUS_PORT(modbus_tx_claim)
#define modbus_rx_active MODBUS_PORT(modbus_rx_active)
#define modbus_restore_rx MODBUS_PORT(modbus_restore_rx)
#define modbus_tx_recovery MODBUS_PORT(modbus_tx_recovery)
#define modbus_tx_init MODBUS_PORT(modbus_tx_init)
#define modbus_tx_config MODBUS_PORT(modbus_tx_config)
#define modbus_tx_empty MODBUS_PORT(modbus_tx_empty)
#define modbus_tx_complete MODBUS_PORT(modbus_tx_complete)
#define modbus_DE_init MODBUS_PORT(modbus_DE_init)
#define modbus_DE_config MODBUS_PORT(modbus_DE_config)
#define modbus_DE_set MODBUS_PORT(modbus_DE_set)
#define modbus_DE_reset MODBUS_PORT(modbus_DE_reset)
#define modbus_tx_start MODBUS_PORT(modbus_tx_start)

bool modbus_tx_claim(void);
bool modbus_rx_active(void);
void modbus_restore_rx(void);
bool modbus_tx_recovery(void);
void modbus_tx_init(baud_t baud);
void modbus_tx_config(void);
void modbus_tx_empty(void);
void modbus_tx_complete(void);
void modbus_DE_init(void);
void modbus_DE_config(void);
void modbus_DE_set(void);
void modbus_DE_reset(void);
void modbus_tx_start(volatile const modbus_buf_t *tx_msg, modbus_buf_size_t msg_len);
