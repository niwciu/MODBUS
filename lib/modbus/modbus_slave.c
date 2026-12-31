/**
 * @file modbus_slave.c
 * @brief Implementation of Modbus slave functions for handling communication and data management.
 * @date 2024-05-31
 *
 * This file contains the implementation of Modbus slave functions that manage communication
 * with a Modbus master. It includes functionalities for reading and writing coils, discrete
 * inputs, holding registers, and input registers. Additionally, it implements a state machine
 * and callbacks for handling Modbus RTU communication.
 *
 * This implementation assumes the use of a Modbus RTU driver for serial communication. It provides
 * functions to initialize the Modbus slave, register application data to Modbus tables, check Modbus
 * requests, and manage various states during the Modbus communication cycle.
 *
 * @see modbus_slave.h
 * @see modbus_public.type.h
 * @see modbus_config.h
 * @see modbus_driver_interface.h
 *
 * @copyright Copyright (c) 2024
 */
#include "modbus_slave.h"
#include "modbus_slave_PDU.h"
#include "modbus_slave_RTU.h"
#include "modbus_RTU.h"
#include "modbus_type.h"
#include "modbus_driver_interface.h"
#include <stddef.h>

#ifdef UNIT_TEST
#define PRIVATE
#else
#define PRIVATE static
#endif
PRIVATE modbus_device_ID_t modbus_slave_ID;
PRIVATE modbus_slave_state_t slave_manager_state_machine = MODBUS_SLAVE_UNKNOWN;
PRIVATE const modbus_RTU_driver_struct_t *slave_RTU_driver = NULL;
PRIVATE modbus_msg_t slave_msg;
PRIVATE modbus_msg_t *slave_msg_ptr = NULL;
PRIVATE volatile modbus_status_flag_t TIMER_1_5_CHAR_FLAG = MODBUS_FLAG_UNKNOWN;
PRIVATE volatile modbus_status_flag_t TIMER_3_5_CHAR_FLAG = MODBUS_FLAG_UNKNOWN;
PRIVATE volatile modbus_status_flag_t FRAME_ERROR_FLAG = MODBUS_FLAG_UNKNOWN;
PRIVATE volatile modbus_status_flag_t RESP_TRANSMITION_FLAG = MODBUS_FLAG_UNKNOWN;
PRIVATE modbus_event_cb_t req_msg_recived_event_cb = NULL;
PRIVATE modbus_event_cb_t resp_msg_send_event_cb = NULL;

static void handle_modbus_slave_idle_state(void);
static void handle_modbus_slave_msg_recived_state(void);
static void handle_modbus_slave_transmitting_resp_state(bool failed);
static void handle_modbus_slave_default_state(void);
static bool validate_init_arguments(modbus_mode_t mode, baud_t baud_rate, parity_t parity, modbus_device_ID_t slave_ID);
static e_modbus_init_t handle_modbus_slave_init(modbus_mode_t mode, baud_t baud_rate, parity_t parity, modbus_device_ID_t slave_ID);
static void init_slave_RTU_driver(baud_t baud_rate, parity_t parity, bool subscribe_first);
static bool slave_ID_is_correct(modbus_device_ID_t slave_ID);
static void init_modbus_data_buffers_and_queues(modbus_mode_t mode);
static void register_msg_req_resp_data_buffers(modbus_mode_t mode);
static bool modbus_slave_req_len_is_correct(const modbus_req_resp_t *req);
static void init_modbus_slave_internall_data(modbus_device_ID_t Slave_ID);
static void modbus_resp_send_callback(void);
static void modbus_T_1_5_char_expired_callback(void);
static void modbus_T_3_5_char_expired_callback(void);
static void modbus_frame_error_callback(void);
static void notify_req_msg_received_event(void);
static void notify_resp_msg_send_event(void);

// A port can override these checks without changing the public driver table.
MODBUS_DRIVER_WEAK bool slave_baud_rate_is_correct(baud_t baud)
{
    return baud_rate_is_correct(baud);
}

MODBUS_DRIVER_WEAK bool slave_subscribe_before_init(void)
{
    return false;
}

MODBUS_DRIVER_WEAK bool slave_modbus_tx_failed(void)
{
    return false;
}

/**
 * @brief Registers application data to Modbus slave coils table.
 *
 * This function registers application data to the Modbus slave coils table at the specified coil address.
 *
 * @param coil_adr Coil address where the application data will be registered.
 * @param app_data_ptr Pointer to the application data to be registered.
 */
void register_app_data_to_modbus_slave_coils_table(modbus_adr_t coil_adr, modbus_coil_disin_t *app_data_ptr)
{
    if (coil_adr < COILS_QTY)
    {
        register_app_data_to_modbus_coils_din_table(Slave_Coils, coil_adr, app_data_ptr);
    }
}

/**
 * @brief Registers application data to Modbus slave discrete inputs table.
 *
 * This function registers application data to the Modbus slave discrete inputs table at the specified address.
 *
 * @param disin_adr Discrete input address where the application data will be registered.
 * @param app_data_ptr Pointer to the application data to be registered.
 */
void register_app_data_to_modbus_slave_din_table(modbus_adr_t disin_adr, modbus_coil_disin_t *app_data_ptr)
{
    if (disin_adr < DISCRET_INPUT_QTY)
    {
        register_app_data_to_modbus_coils_din_table(Slave_Discrete_Inputs, disin_adr, app_data_ptr);
    }
}

/**
 * @brief Registers application data to Modbus slave input registers table.
 *
 * This function registers application data to the Modbus slave input registers table at the specified register address.
 *
 * @param reg_adr Register address where the application data will be registered.
 * @param app_data_ptr Pointer to the application data to be registered.
 */
void register_app_data_to_modbus_slave_inreg_table(modbus_adr_t reg_adr, modbus_reg_t *app_data_ptr)
{
    if (reg_adr < INPUT_REG_QTY)
    {
        register_app_data_to_modbus_reg_table(Slave_Input_Registers, reg_adr, app_data_ptr);
    }
}

/**
 * @brief Registers application data to Modbus slave holding registers table.
 *
 * This function registers application data to the Modbus slave holding registers table at the specified register address.
 *
 * @param reg_adr Register address where the application data will be registered.
 * @param app_data_ptr Pointer to the application data to be registered.
 */
void register_app_data_to_modbus_slave_hreg_table(modbus_adr_t reg_adr, modbus_reg_t *app_data_ptr)
{
    if (reg_adr < HOLDING_REG_QTY)
    {
        register_app_data_to_modbus_reg_table(Slave_Holding_Registers, reg_adr, app_data_ptr);
    }
}

/**
 * @brief Registers callback for Modbus slave request received event.
 *
 * This function registers a callback function that will be invoked when a valid Modbus request message
 * is received by the slave. (valid message recive confirmation)
 *
 * @param callback Function pointer to the callback to be registered.
 */
void register_slave_req_recived_event_cb(modbus_event_cb_t callback)
{
    req_msg_recived_event_cb = callback;
}

/**
 * @brief Registers callback for Modbus slave response sent event.
 *
 * This function registers a callback function that will be invoked when a Modbus response message
 * is sent by the slave. (msg send confirmation)
 *
 * @param callback Function pointer to the callback to be registered.
 */
void register_slave_resp_send_event_cb(modbus_event_cb_t callback)
{
    resp_msg_send_event_cb = callback;
}

/**
 * @brief Initializes the Modbus slave.
 *
 * This function initializes the Modbus slave based on the specified mode, baud rate, parity, and slave ID.
 * It sets up data buffers, initializes the Modbus driver for communication, and prepares internal data structures.
 *
 * @param mode Modbus mode (e.g., RTU).
 * @param baud_rate Baud rate for serial communication.
 * @param parity Parity for serial communication.
 * @param slave_ID Modbus slave ID.
 * @return MODBUS_INIT_OK on success, MODBUS_INIT_INVALID_ARG_ERR for invalid parameters
 *         or MODBUS_INIT_DRIVER_INIT_ERR for a missing or incomplete driver.
 * @note A rejected initialization leaves the previous configuration unchanged.
 */
e_modbus_init_t modbus_slave_init(modbus_mode_t mode, baud_t baud_rate, parity_t parity, modbus_device_ID_t slave_ID)
{
    e_modbus_init_t init_status = MODBUS_INIT_INVALID_ARG_ERR;
    if (validate_init_arguments(mode, baud_rate, parity, slave_ID))
    {
        init_status = handle_modbus_slave_init(mode, baud_rate, parity, slave_ID);
    }
    return init_status;
}

/**
 * @brief Checks for incoming Modbus requests and processes them.
 *
 * This function checks the Modbus slave state machine and handles Modbus requests accordingly.
 * It transitions between different states (idle, message received, transmitting response) based on
 * the state of flags indicating timer expirations and frame errors during Modbus communication.
 *
 * @warning This function needs to be called periodically to keep the Modbus slave application running and operational.
 */
void check_modbus_request(void)
{
    static bool manager_active;
    if (manager_active)
    {
        return;
    }
    manager_active = true;
    switch (slave_manager_state_machine)
    {
    case MODBUS_SLAVE_IDLE:
        handle_modbus_slave_idle_state();
        break;
    case MODBUS_SLAVE_MSG_RECIVED:
        handle_modbus_slave_msg_recived_state();
        break;
    case MODBUS_SLAVE_TRANSMITTING_RESP:
        handle_modbus_slave_transmitting_resp_state(slave_modbus_tx_failed());
        break;
    default:
        handle_modbus_slave_default_state();
        break;
    }
    manager_active = false;
}

/**
 * @brief Handles the Modbus slave state machine in the idle state.
 *
 * This function handles the Modbus slave state machine when it is in the idle state.
 * It checks for the expiration of the 1.5 character time and initiates reception of Modbus messages.
 */
static void handle_modbus_slave_idle_state(void)
{
    if (TIMER_1_5_CHAR_FLAG == MODBUS_FLAG_SET)
    {
        modbus_ret_t RTU_status;
        TIMER_1_5_CHAR_FLAG = MODBUS_FLAG_CLEARED;
        RTU_status = modbus_RTU_recv(slave_msg_ptr->req.data, slave_msg_ptr->req.len, modbus_slave_ID);
        if ((RET_OK != RTU_status) || !modbus_slave_req_len_is_correct(&slave_msg_ptr->req))
        {
            FRAME_ERROR_FLAG = MODBUS_FLAG_SET;
        }
        slave_manager_state_machine = MODBUS_SLAVE_MSG_RECIVED;
    }
}

/**
 * @brief Handles the Modbus slave state machine in the message received state.
 *
 * This function handles the Modbus slave state machine when it is in the message received state.
 * It checks for frame errors and the expiration of the 3.5 character time before preparing
 * and transmitting the Modbus response message.
 */
static void handle_modbus_slave_msg_recived_state(void)
{
    if ((MODBUS_FLAG_SET == FRAME_ERROR_FLAG) && (MODBUS_FLAG_SET == TIMER_3_5_CHAR_FLAG))
    {
        slave_msg_ptr->req.len = 0;
        slave_manager_state_machine = MODBUS_SLAVE_IDLE;
        FRAME_ERROR_FLAG = MODBUS_FLAG_CLEARED;
        TIMER_1_5_CHAR_FLAG = MODBUS_FLAG_CLEARED;
        TIMER_3_5_CHAR_FLAG = MODBUS_FLAG_CLEARED;
    }
    else if ((MODBUS_FLAG_CLEARED == FRAME_ERROR_FLAG) && (MODBUS_FLAG_SET == TIMER_3_5_CHAR_FLAG))
    {
        notify_req_msg_received_event();
        parse_master_request_and_prepare_resp(slave_msg_ptr);
        modbus_RTU_send(slave_msg_ptr->resp.data, &slave_msg_ptr->resp.len, modbus_slave_ID);
        // The next RX interrupt may precede the next manager call.
        slave_msg_ptr->req.len = 0;
        RESP_TRANSMITION_FLAG = MODBUS_FLAG_SET;
        slave_manager_state_machine = MODBUS_SLAVE_TRANSMITTING_RESP;
        TIMER_3_5_CHAR_FLAG = MODBUS_FLAG_CLEARED;
        slave_RTU_driver->send(slave_msg_ptr->resp.data, slave_msg_ptr->resp.len);
    }
    else
    {
        // Do nothing until flags are set as expected
    }
}

/**
 * @brief Handles the Modbus slave state machine in the transmitting response state.
 *
 * This function handles the Modbus slave state machine when it is in the transmitting response state.
 * It checks for the completion of response transmission before transitioning back to the idle state.
 */
static void handle_modbus_slave_transmitting_resp_state(bool failed)
{
    if (failed || (MODBUS_FLAG_CLEARED == RESP_TRANSMITION_FLAG))
    {
        RESP_TRANSMITION_FLAG = MODBUS_FLAG_CLEARED;
        slave_manager_state_machine = MODBUS_SLAVE_IDLE;
        slave_msg_ptr->resp.len = 0;
        if (!failed)
        {
            notify_resp_msg_send_event();
        }
    }
}

/**
 * @brief Handles the Modbus slave state machine in the default state.
 *
 * This function handles the Modbus slave state machine when it is in an unknown state.
 * It resets all flags and clears data buffers to ensure a clean state transition.
 */
static void handle_modbus_slave_default_state(void)
{
    slave_manager_state_machine = MODBUS_SLAVE_IDLE;
    TIMER_1_5_CHAR_FLAG = MODBUS_FLAG_CLEARED;
    TIMER_3_5_CHAR_FLAG = MODBUS_FLAG_CLEARED;
    FRAME_ERROR_FLAG = MODBUS_FLAG_CLEARED;
    RESP_TRANSMITION_FLAG = MODBUS_FLAG_CLEARED;
    if (NULL != slave_msg_ptr)
    {
        slave_msg_ptr->resp.len = 0;
        slave_msg_ptr->req.len = 0;
    }
}

static bool validate_init_arguments(modbus_mode_t mode, baud_t baud_rate, parity_t parity, modbus_device_ID_t slave_ID)
{
    return (mode_is_correct(mode) &&
            slave_baud_rate_is_correct(baud_rate) &&
            parity_is_correct(parity) &&
            slave_ID_is_correct(slave_ID));
}

static bool slave_ID_is_correct(modbus_device_ID_t slave_ID)
{
    return ((slave_ID >= 1) && (slave_ID <= 247));
}

static e_modbus_init_t handle_modbus_slave_init(modbus_mode_t mode, baud_t baud_rate, parity_t parity, modbus_device_ID_t slave_ID)
{
    const modbus_RTU_driver_struct_t *driver = get_slave_RTU_driver_interface();
    if (!RTU_driver_is_valid(driver))
    {
        return MODBUS_INIT_DRIVER_INIT_ERR;
    }

    slave_RTU_driver = driver;
    init_modbus_data_buffers_and_queues(mode);
    init_modbus_slave_internall_data(slave_ID);
    init_slave_RTU_driver(baud_rate, parity, slave_subscribe_before_init());
    slave_RTU_driver->enable_rcev(&slave_msg_ptr->req);
    return MODBUS_INIT_OK;
}

static void init_slave_RTU_driver(baud_t baud_rate, parity_t parity, bool subscribe_first)
{
    if (!subscribe_first)
    {
        slave_RTU_driver->init(baud_rate, parity);
    }
    slave_RTU_driver->subscribe_msg_tx_done_cb(modbus_resp_send_callback);
    slave_RTU_driver->subscribe_t_1_5_char_expired_cb(modbus_T_1_5_char_expired_callback);
    slave_RTU_driver->subscribe_t_3_5_char_expired_cb(modbus_T_3_5_char_expired_callback);
    slave_RTU_driver->subscribe_modbus_frame_error_cb(modbus_frame_error_callback);
    if (subscribe_first)
    {
        slave_RTU_driver->init(baud_rate, parity);
    }
}

/**
 * @brief Initializes Modbus data buffers and queues based on the specified mode.
 *
 * This function initializes Modbus data buffers and queues based on the specified mode (e.g., RTU).
 * It registers request and response data buffers to be used for Modbus communication.
 *
 * @param mode Modbus mode (e.g., RTU).
 */
static void init_modbus_data_buffers_and_queues(modbus_mode_t mode)
{
    register_msg_req_resp_data_buffers(mode);
    slave_msg_ptr = &slave_msg;
    slave_msg.req.len = 0;
    slave_msg.resp.len = 0;
}

/**
 * @brief Registers message request and response data buffers based on the specified mode.
 *
 * This function registers message request and response data buffers based on the specified mode (e.g., RTU).
 * It sets up the data buffers used for Modbus communication.
 *
 * @param mode Modbus mode (e.g., RTU).
 */
static void register_msg_req_resp_data_buffers(modbus_mode_t mode)
{
    if (RTU == mode)
    {
        slave_msg.req.data = slave_RTU_req_buf;
        slave_msg.resp.data = slave_RTU_resp_buf;
    }
}

static bool modbus_slave_req_len_is_correct(const modbus_req_resp_t *req)
{
    modbus_fun_code_t fun_code = req->data[MODBUS_FUNCTION_CODE_IDX];
    if ((MODBUS_WRITE_MULTIPLE_COILS_FUNC_CODE == fun_code) || (MODBUS_WRITE_MULTIPLE_REGISTER_FUNC_CODE == fun_code))
    {
        return ((req->len >= MODBUS_WRITE_MULTI_REQUEST_LEN + MODBUS_CRC_LEN) && (req->len == MODBUS_WRITE_MULTI_REQUEST_LEN + req->data[MODBUS_REQUEST_BYTE_CNT_IDX] + MODBUS_CRC_LEN));
    }
    if ((MODBUS_READ_COILS_FUNC_CODE <= fun_code) && (MODBUS_WRITE_SINGLE_REGISTER_FUNC_CODE >= fun_code))
    {
        return (req->len == MODBUS_READ_REQUEST_LEN + MODBUS_CRC_LEN);
    }
    // Unknown functions are handled by the PDU exception handler.
    return true;
}

/**
 * @brief Initializes internal Modbus slave data based on the specified slave ID.
 *
 * This function initializes internal Modbus slave data based on the specified slave ID.
 * It sets up the slave ID and initializes state machine flags for communication handling.
 *
 * @param Slave_ID Modbus slave ID.
 */
static void init_modbus_slave_internall_data(modbus_device_ID_t Slave_ID)
{
    modbus_slave_ID = Slave_ID;

    slave_manager_state_machine = MODBUS_SLAVE_IDLE;

    TIMER_1_5_CHAR_FLAG = MODBUS_FLAG_CLEARED;
    TIMER_3_5_CHAR_FLAG = MODBUS_FLAG_CLEARED;
    FRAME_ERROR_FLAG = MODBUS_FLAG_CLEARED;
    RESP_TRANSMITION_FLAG = MODBUS_FLAG_CLEARED;
}

/**
 * @brief Modbus response send callback function.
 *
 * This function serves as a callback handler when a Modbus response is successfully sent.
 * It clears the response transmission flag to indicate completion of response transmission.
 */
static void modbus_resp_send_callback(void)
{
    RESP_TRANSMITION_FLAG = MODBUS_FLAG_CLEARED;
}

/**
 * @brief Modbus T_1_5 character time expired callback function.
 *
 * This function serves as a callback handler when the T_1_5 character time has expired in Modbus communication.
 * It sets the timer flag to initiate the reception of Modbus messages.
 */
static void modbus_T_1_5_char_expired_callback(void)
{
    TIMER_1_5_CHAR_FLAG = MODBUS_FLAG_SET;
}

/**
 * @brief Modbus T_3_5 character time expired callback function.
 *
 * This function serves as a callback handler when the T_3_5 character time has expired in Modbus communication.
 * It sets the timer flag to handle frame errors and prepare for response transmission.
 */
static void modbus_T_3_5_char_expired_callback(void)
{
    TIMER_3_5_CHAR_FLAG = MODBUS_FLAG_SET;
}

/**
 * @brief Modbus frame error callback function.
 *
 * This function serves as a callback handler when a frame error occurs in Modbus communication.
 * It sets the frame error flag to handle communication errors and reset message reception.
 */
static void modbus_frame_error_callback(void)
{
    FRAME_ERROR_FLAG = MODBUS_FLAG_SET;
}

/**
 * @brief Notifies registered callback about received Modbus request message.
 *
 * This function invokes the registered callback to notify that a Modbus request message
 * has been successfully received by the slave.
 */
static void notify_req_msg_received_event(void)
{
    if (req_msg_recived_event_cb != NULL)
    {
        req_msg_recived_event_cb();
    }
}

/**
 * @brief Notifies registered callback about sent Modbus response message.
 *
 * This function invokes the registered callback to notify that a Modbus response message
 * has been successfully sent by the slave.
 */
static void notify_resp_msg_send_event(void)
{
    if (resp_msg_send_event_cb != NULL)
    {
        resp_msg_send_event_cb();
    }
}