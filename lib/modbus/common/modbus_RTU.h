/**
 * @file modbus_RTU.h
 * @brief Header file for Modbus RTU communication protocol implementation.
 *
 * This header file defines functions for sending and receiving Modbus messages using the
 * RTU (Remote Terminal Unit) communication protocol. It includes function declarations
 * for sending and receiving Modbus RTU messages.
 *
 * @author niwciu (niwciu@gmail.com)
 * @date 2024-05-14
 * @version 0.0.1
 *
 * @copyright Copyright (c) 2024
 */
#ifndef _MODBUS_RTU_H_
#define _MODBUS_RTU_H_

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */
#include "modbus_type.h"
#include "modbus_public_type.h"
#include "modbus_driver_interface.h"

#if defined(__GNUC__) || defined(__clang__)
#define MODBUS_DRIVER_WEAK __attribute__((weak))
#else
#define MODBUS_DRIVER_WEAK
#endif

    bool master_baud_rate_is_correct(baud_t baud);
    bool slave_baud_rate_is_correct(baud_t baud);
    bool master_subscribe_before_init(void);
    bool master_bind_rx_buffer(modbus_req_resp_t *recv_buf, modbus_device_ID_t slave_ID);
    bool master_modbus_tx_blocked(void);
    bool master_modbus_tx_deferred(void);
    bool master_modbus_tx_failed(void);
    bool slave_subscribe_before_init(void);
    bool slave_modbus_tx_failed(void);
    modbus_ret_t modbus_RTU_send(volatile modbus_buf_t *buf, volatile modbus_buf_size_t *msg_len, modbus_device_ID_t slave_ID);
    modbus_ret_t modbus_RTU_recv(volatile const modbus_buf_t *buf, modbus_buf_size_t msg_len, modbus_device_ID_t slave_ID);
    bool mode_is_correct(modbus_mode_t mode);
    bool baud_rate_is_correct(baud_t baud_rate);
    bool parity_is_correct(parity_t parity);
    bool RTU_driver_is_valid(const modbus_RTU_driver_struct_t *slave_RTU_driver);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif /* _MODBUS_RTU_H_ */