#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <lvgl.h>
#include <Wire.h>
#include "CST816T.h"
#include "app_log.h"
#include "ui.h"
#include "INA.h"
#include "stdio.h"
#include "driver/ledc.h"
#include "driver/pcnt.h"
#include "driver/gpio.h"
#include "soc/pcnt_struct.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <esp_log.h>
#include <esp_task_wdt.h>
#include <esp_heap_caps.h>
#include <Preferences.h>
#include <cstring>
#if ARDUINO_USB_MODE && !ARDUINO_USB_CDC_ON_BOOT
#include "HWCDC.h"
#endif
#define I2C_SDA 18 // 触摸SDA引脚
#define I2C_SCL 21 // 触摸SCL引脚
#define RST_N_PIN 16
#define INT_N_PIN 18
#define RIGHT_PIN 38
#define LEFT_PIN 39
#define PUSH_PIN 40
#define SERVO_REPEAT_INITIAL_DELAY_MS 250
#define SERVO_REPEAT_INTERVAL_MS 70
#define SERVO_REPEAT_MIN_INTERVAL_MS 20
#define SPI_RAW_FLUSH_IDLE_MS 20
#define SPI_INTERBYTE_DELAY_US 5
#define SERVO_REPEAT_ACCEL_WINDOW_MS 1200
#define BUZZER_FEEDBACK_DURATION_MS 100
#define PCNT_UNIT PCNT_UNIT_0                                         // 使用PCNT单元0
#define LONG_PRESS_THRESHOLD 300                                      // 定义长按时间阈值
#define SHORT_PRESS_THRESHOLD 10                                      // 定义短按时间阈值
#define SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"           // 服务UUID
#define CHARACTERISTIC_UUID_RX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E" // 接收特征UUID
#define CHARACTERISTIC_UUID_TX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E" // 发送特征UUID

int adcValues[SAMPLE_COUNT];                                   // 存储ADC采样数值
char maxValueStr[20], minValueStr[20], peakToPeakValueStr[20]; // 存最大最小峰峰值

volatile int pulseCount = 0;
float frequency = 0.0;
char freqencyStr[20];
int16_t count = 0;

unsigned long previousMillis = 0; // 记录上次读取计数的时间

const long interval = 125; // 设置脉冲读取间隔为125毫秒

INA_Class INA;
int8_t request_index = 0;
char voltageStr[20], currentStr[20], powerStr[20], mAHStr[20]; // 存储ina226测量数据
uint64_t vol, cur, wat;
double v, a, w;
volatile uint8_t deviceNumber = UINT8_MAX;
volatile uint64_t sumBusMillVolts = 0;
volatile int64_t sumBusMicroAmps = 0;
volatile uint8_t readings = 0;
volatile int64_t mAH = 0;

int ina266_flag = 0;
int mcp4107_flag = 0;
int pwm_flag = 0;
int servo_flag = 0;
int i2cscan_flag = 0;
int spi_bridge_flag = 0;
int uart_helper_flag = 0;
int DSO_flag = 0;
int BluetoothSerial_flag = 0;
int FREcount_flag = 0;

int pwm_Freq = 0;
int pwm_Duty = 0;
int servo_angle = 90;

int new_pwm_Freq = 0;
int new_pwm_Duty = 0;
int new_servo_angle = -1;
bool buzzer_ledc_ready = false;
bool pwm_ledc_ready = false;
bool servo_ledc_ready = false;
bool buzzer_feedback_active = false;
uint8_t servo_resolution_bits = 0;
float buzzer_volume_percent = 0.5f;
unsigned long buzzer_feedback_end_ms = 0;
int power_preset_11v = 0x10;
int power_preset_5v = 0x2C;
int power_preset_3v3 = 0x56;
int power_boot_preset = 0x56;
int mcp4107_target_value = 0x56;

int mcp4107_value;
long currentBaudRate = 115200; // 定义初始波特率
lv_indev_t *indev_keypad;
byte error, address;
int nDevices;
// 在这里设置屏幕尺寸
static const uint32_t screenWidth = TFT_WIDTH;
static const uint32_t screenHeight = TFT_HEIGHT;
// lvgl显示存储数组
static lv_disp_draw_buf_t draw_buf;
static lv_color_t *draw_buf_pixels = nullptr;
static size_t draw_buf_pixel_count = 0;
static size_t draw_buf_size_bytes = 0;
static bool log_config_enabled = true;
static app_log_channel_t log_config_channel = APP_LOG_CHANNEL_USB;
static app_log_level_t log_config_level = APP_LOG_LEVEL_INFO;
static bool ble_usb_passthrough_enabled = false;
CST816T cst816t(I2C_SDA, I2C_SCL, RST_N_PIN, INT_N_PIN);
hw_timer_t *tim1 = NULL;
TFT_eSPI tft = TFT_eSPI();
Preferences prefs;
extern "C" void save_persistent_settings(void);

static void apply_configured_log_state(void);
static void discard_serial_input(void);
#if ARDUINO_USB_MODE && !ARDUINO_USB_CDC_ON_BOOT
static bool uartHelperUsbStarted = false;
static bool uartHelperBridgeRunning = false;
static bool uartHelperUsbConnected = false;
static long uartHelperBridgeBaud = 0;
static bool uartHelperBridgeStatusShown = false;
static bool i2cHelperBridgeRunning = false;
static bool i2cHelperBridgeStatusShown = false;
static bool bleUsbPassthroughActive = false;
static String i2cHelperCommandBuffer;
static bool i2cHelperRawMode = false;
static int i2cHelperCurrentAddress = -1;
static uint8_t i2cHelperRawBuffer[64];
static size_t i2cHelperRawBufferLen = 0;
static unsigned long i2cHelperRawLastByteMs = 0;
static bool spiHelperBridgeRunning = false;
static bool spiHelperBridgeStatusShown = false;
static String spiHelperCommandBuffer;
static bool spiHelperRawMode = false;
static uint8_t spiHelperRawBuffer[64];
static size_t spiHelperRawBufferLen = 0;
static unsigned long spiHelperRawLastByteMs = 0;
static uint32_t spiHelperFrequency = 1000000;
static uint8_t spiHelperMode = SPI_MODE0;
static SPIClass spiBridge(HSPI);
static bool spiBridgeStarted = false;
static bool bleBridgeRunning = false;
static lv_obj_t *i2cHelperOutputTextArea = NULL;
static lv_obj_t *spiHelperOutputTextArea = NULL;
static portMUX_TYPE bleRxMux = portMUX_INITIALIZER_UNLOCKED;
static volatile size_t bleRxHead = 0;
static volatile size_t bleRxTail = 0;
static uint8_t bleRxQueue[512];

static constexpr int EXTERNAL_I2C_SDA = 6;
static constexpr int EXTERNAL_I2C_SCL = 7;
static constexpr int INTERNAL_I2C_SDA = 18;
static constexpr int INTERNAL_I2C_SCL = 21;
static constexpr int SPI_BRIDGE_CS = 6;    // UI pin 8
static constexpr int SPI_BRIDGE_SCLK = 7;  // UI pin 7
static constexpr int SPI_BRIDGE_MISO = 44; // UI pin 12
static constexpr int SPI_BRIDGE_MOSI = 43; // UI pin 13
static constexpr size_t I2C_LISTEN_MAX_BYTES = 64;
static constexpr size_t I2C_LISTEN_QUEUE_DEPTH = 8;

enum class UpperTransport : uint8_t
{
  Usb,
  Ble
};

enum class BleProtocolMode : uint8_t
{
  Uart,
  I2cBridge,
  I2cListen,
  Spi
};

enum class I2cTransportMode : uint8_t
{
  None,
  Bridge,
  Listen
};

struct I2cSniffEvent
{
  uint8_t address = 0;
  bool read = false;
  bool anyNack = false;
  bool overflow = false;
  uint8_t dataLen = 0;
  uint8_t data[I2C_LISTEN_MAX_BYTES] = {0};
};

static I2cTransportMode i2cActiveMode = I2cTransportMode::None;
static portMUX_TYPE i2cListenMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool i2cListenEnabled = false;
static volatile bool i2cListenTransactionActive = false;
static volatile bool i2cListenAddressCaptured = false;
static volatile bool i2cListenRead = false;
static volatile bool i2cListenAnyNack = false;
static volatile bool i2cListenOverflow = false;
static volatile uint8_t i2cListenAddress = 0;
static volatile uint8_t i2cListenCurrentByte = 0;
static volatile uint8_t i2cListenBitCount = 0;
static volatile bool i2cListenAwaitingAck = false;
static volatile uint8_t i2cListenDataLen = 0;
static volatile uint8_t i2cListenData[I2C_LISTEN_MAX_BYTES] = {0};
static volatile bool i2cListenPrevSdaHigh = true;
static volatile uint8_t i2cListenQueueWrite = 0;
static volatile uint8_t i2cListenQueueRead = 0;
static volatile uint32_t i2cListenDroppedEvents = 0;
static I2cSniffEvent i2cListenQueue[I2C_LISTEN_QUEUE_DEPTH];
static bool i2cListenInterruptsAttached = false;
static bool logFilterInstalled = false;
static void begin_usb_logging_if_needed(void);

static void install_log_filter_once(void)
{
  if (logFilterInstalled)
  {
    return;
  }

  app_log_init(begin_usb_logging_if_needed);
  app_log_install_esp_sink();
  logFilterInstalled = true;
}

static void apply_configured_log_state(void)
{
  app_log_set_level(log_config_level);
  app_log_set_channel(log_config_channel);
  app_log_set_enabled(log_config_enabled);
}

static void begin_usb_logging_if_needed(void)
{
  if (!uartHelperUsbStarted)
  {
    USBSerial.setRxBufferSize(512);
    USBSerial.setTxTimeoutMs(0);
    USBSerial.begin();
    uartHelperUsbStarted = true;
    uartHelperUsbConnected = (bool)USBSerial;
  }
}

static void route_debug_output_to_uart0(void)
{
  app_log_state_t state = app_log_get_effective_state();
  state.enabled = true;
  state.channel = APP_LOG_CHANNEL_UART0;
  app_log_push_override(state);
}

static void route_debug_output_to_usb(void)
{
  app_log_resume_all();
  apply_configured_log_state();
}

static app_log_channel_t sanitize_log_channel(int raw_channel)
{
  switch (raw_channel)
  {
  case APP_LOG_CHANNEL_NONE:
  case APP_LOG_CHANNEL_UART0:
  case APP_LOG_CHANNEL_USB:
    return (app_log_channel_t)raw_channel;
  default:
    return APP_LOG_CHANNEL_USB;
  }
}

static app_log_level_t sanitize_log_level(int raw_level)
{
  switch (raw_level)
  {
  case APP_LOG_LEVEL_ERROR:
  case APP_LOG_LEVEL_WARN:
  case APP_LOG_LEVEL_INFO:
  case APP_LOG_LEVEL_DEBUG:
    return (app_log_level_t)raw_level;
  default:
    return APP_LOG_LEVEL_INFO;
  }
}

extern "C" bool get_app_log_enabled(void)
{
  return log_config_enabled;
}

extern "C" void set_app_log_enabled(bool enabled)
{
  log_config_enabled = enabled;
  apply_configured_log_state();
}

extern "C" app_log_channel_t get_app_log_channel(void)
{
  return log_config_channel;
}

extern "C" void set_app_log_channel(app_log_channel_t channel)
{
  log_config_channel = sanitize_log_channel((int)channel);
  apply_configured_log_state();
}

extern "C" app_log_level_t get_app_log_level(void)
{
  return log_config_level;
}

extern "C" void set_app_log_level(app_log_level_t level)
{
  log_config_level = sanitize_log_level((int)level);
  apply_configured_log_state();
}

extern "C" bool get_ble_usb_passthrough_enabled(void)
{
  return ble_usb_passthrough_enabled;
}

extern "C" void set_ble_usb_passthrough_enabled(bool enabled)
{
  ble_usb_passthrough_enabled = enabled;
}

static bool allocate_lvgl_draw_buffer(void)
{
  const size_t screen_pixels = (size_t)screenWidth * (size_t)screenHeight;
  const size_t full_mode_divisors[] = {2, 4, 8, 12};
  const size_t *divisors = full_mode_divisors;
  const size_t divisor_count = sizeof(full_mode_divisors) / sizeof(full_mode_divisors[0]);

  for (size_t index = 0; index < divisor_count; ++index)
  {
    size_t candidate_pixels = screen_pixels / divisors[index];
    if (candidate_pixels < screenWidth * 8U)
    {
      candidate_pixels = screenWidth * 8U;
    }

    lv_color_t *candidate = (lv_color_t *)heap_caps_malloc(candidate_pixels * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (candidate != nullptr)
    {
      draw_buf_pixels = candidate;
      draw_buf_pixel_count = candidate_pixels;
      draw_buf_size_bytes = candidate_pixels * sizeof(lv_color_t);
      APP_LOGI("lvgl", "draw buffer %u bytes (%u pixels)\r\n",
               (unsigned)draw_buf_size_bytes,
               (unsigned)draw_buf_pixel_count);
      return true;
    }
  }

  APP_LOGE("lvgl", "draw buffer allocation failed\r\n");
  return false;
}
static void uart_helper_set_status(const char *message, bool clear_first)
{
  if (uart_extarea == NULL || !lv_obj_is_valid(uart_extarea))
  {
    return;
  }

  if (clear_first)
  {
    lv_textarea_set_text(uart_extarea, "");
  }

  lv_textarea_add_text(uart_extarea, message);

  size_t length = strlen(message);
  if (length == 0 || message[length - 1] != '\n')
  {
    lv_textarea_add_text(uart_extarea, "\n");
  }
}

static void i2c_helper_set_status(const char *message, bool clear_first)
{
  if (i2c_extarea == NULL || !lv_obj_is_valid(i2c_extarea))
  {
    return;
  }

  if (clear_first)
  {
    lv_textarea_set_text(i2c_extarea, "");
  }

  lv_textarea_add_text(i2c_extarea, message);

  size_t length = strlen(message);
  if (length == 0 || message[length - 1] != '\n')
  {
    lv_textarea_add_text(i2c_extarea, "\n");
  }
}

static String format_i2c_bytes(const uint8_t *data, size_t len);
static bool parse_i2c_value(const char *token, long &value);
static bool parse_spi_frequency_value(const char *token, uint32_t &value);
static void upper_transport_send_line(UpperTransport transport, const String &text);
static BleProtocolMode get_ble_protocol_mode(long *selectedBaud = nullptr);
static I2cTransportMode get_i2c_page_mode(void);
static void i2c_helper_reset_command_mode(void);
static void spi_helper_reset_command_mode(void);
static void i2c_bridge_process_bytes(const uint8_t *data, size_t len, UpperTransport transport, lv_obj_t *textarea);
static void spi_bridge_process_bytes(const uint8_t *data, size_t len, UpperTransport transport, lv_obj_t *textarea);
static void i2c_bridge_flush_idle(UpperTransport transport, lv_obj_t *textarea);
static void spi_bridge_flush_idle(UpperTransport transport, lv_obj_t *textarea);
static bool ble_uses_i2c_backend(void);
static bool ble_uses_spi_backend(void);
static void ensure_i2c_mode(I2cTransportMode mode);
static void stop_i2c_backend(void);
static void stop_spi_backend(bool restoreDebugOutput);
static void start_i2c_listener(void);
static void stop_i2c_listener(void);
static void drain_i2c_listener_events(UpperTransport transport, lv_obj_t *textarea);
static void restore_internal_i2c_bus(void);
static void begin_external_i2c_bus(void);
static void i2c_helper_reset_raw_mode(void);
static String i2c_helper_flush_raw_buffer(void);
static String spi_helper_flush_raw_buffer(void);
static void ble_queue_rx_bytes(const uint8_t *data, size_t len);
static size_t ble_dequeue_rx_bytes(uint8_t *data, size_t maxLen);
static void ble_clear_rx_queue(void);
static void discard_usb_serial_input(void);
static void discard_serial_input(void);
static String handle_i2c_command_batch(const String &command_batch);
static String handle_spi_command_batch(const String &command_batch);
static void stop_uart_bridge_backend(bool restoreDebugOutput);
static void apply_ble_transport_bytes(const uint8_t *data, size_t len, BleProtocolMode mode, lv_obj_t *textarea, UpperTransport transport);

static void append_directional_bytes_to_ui(lv_obj_t *textarea, const char *prefix, const uint8_t *data, size_t len)
{
  if (textarea == NULL || !lv_obj_is_valid(textarea) || prefix == NULL || data == NULL || len == 0)
  {
    return;
  }

  lv_textarea_add_text(textarea, prefix);

  char text[65];
  size_t out = 0;

  for (size_t i = 0; i < len; ++i)
  {
    char c = (char)data[i];
    if (c == '\0')
    {
      continue;
    }

    if (c == '\r')
    {
      text[out++] = '\\';
      text[out++] = 'r';
    }
    else if (c == '\n')
    {
      text[out++] = '\\';
      text[out++] = 'n';
    }
    else
    {
      if ((unsigned char)c < 0x20 && c != '\t')
      {
        c = '.';
      }
      text[out++] = c;
    }

    if (out == sizeof(text) - 1)
    {
      text[out] = '\0';
      lv_textarea_add_text(textarea, text);
      out = 0;
    }
  }

  if (out > 0)
  {
    text[out] = '\0';
    lv_textarea_add_text(textarea, text);
  }

  lv_textarea_add_text(textarea, "\n");
}

static void i2c_helper_append_text(const char *prefix, const String &text)
{
  lv_obj_t *target = i2cHelperOutputTextArea != NULL ? i2cHelperOutputTextArea : i2c_extarea;
  append_directional_bytes_to_ui(target, prefix, (const uint8_t *)text.c_str(), text.length());
}

static void spi_helper_append_text(const char *prefix, const String &text)
{
  lv_obj_t *target = spiHelperOutputTextArea != NULL ? spiHelperOutputTextArea : spi_extarea;
  append_directional_bytes_to_ui(target, prefix, (const uint8_t *)text.c_str(), text.length());
}

static void spi_helper_append_bytes(const char *prefix, const uint8_t *data, size_t len)
{
  String text = format_i2c_bytes(data, len);
  lv_obj_t *target = spiHelperOutputTextArea != NULL ? spiHelperOutputTextArea : spi_extarea;
  append_directional_bytes_to_ui(target, prefix, (const uint8_t *)text.c_str(), text.length());
}

static void spi_bridge_begin_hardware(void)
{
  if (spiBridgeStarted)
  {
    return;
  }

  Serial.end();
  pinMode(SPI_BRIDGE_CS, OUTPUT);
  digitalWrite(SPI_BRIDGE_CS, HIGH);
  spiBridge.begin(SPI_BRIDGE_SCLK, SPI_BRIDGE_MISO, SPI_BRIDGE_MOSI, -1);
  spiBridgeStarted = true;
}

static void spi_bridge_end_hardware(void)
{
  if (!spiBridgeStarted)
  {
    return;
  }

  digitalWrite(SPI_BRIDGE_CS, HIGH);
  spiBridge.end();
  spiBridgeStarted = false;
  Serial.begin(currentBaudRate);
}

static void spi_bridge_transfer_bytes(const uint8_t *tx, uint8_t *rx, size_t len)
{
  if (!spiBridgeStarted || tx == NULL || rx == NULL || len == 0)
  {
    return;
  }

  SPISettings settings(spiHelperFrequency, MSBFIRST, spiHelperMode);
  spiBridge.beginTransaction(settings);
  digitalWrite(SPI_BRIDGE_CS, LOW);
  for (size_t i = 0; i < len; ++i)
  {
    rx[i] = spiBridge.transfer(tx[i]);
    if (i + 1 < len)
    {
      delayMicroseconds(SPI_INTERBYTE_DELAY_US);
    }
  }
  digitalWrite(SPI_BRIDGE_CS, HIGH);
  spiBridge.endTransaction();
}

static String spi_helper_flush_raw_buffer(void)
{
  if (spiHelperRawBufferLen == 0)
  {
    return String();
  }

  uint8_t rx[64];
  size_t len = spiHelperRawBufferLen;
  spi_helper_append_bytes("TX -> ", spiHelperRawBuffer, len);
  spi_bridge_transfer_bytes(spiHelperRawBuffer, rx, len);
  spiHelperRawBufferLen = 0;

  String response = format_i2c_bytes(rx, len);
  return response;
}

static String handle_spi_command_line(const String &command_line)
{
  char buffer[256];
  command_line.toCharArray(buffer, sizeof(buffer));

  char *argv[64];
  int argc = 0;
  char *token = strtok(buffer, " \t,");
  while (token != NULL && argc < (int)(sizeof(argv) / sizeof(argv[0])))
  {
    argv[argc++] = token;
    token = strtok(NULL, " \t,");
  }

  if (argc == 0)
  {
    return String("ERR empty command");
  }

  String op = argv[0];
  op.toUpperCase();

  if (op == "HELP")
  {
    return String("HELP | X <byte...> | MODE <0-3> | FREQ <value>[HZ|KHZ|MHZ] | RAW ON");
  }

  if (op == "MODE")
  {
    if (argc != 2)
    {
      return String("ERR usage: MODE <0-3>");
    }

    long mode_value = 0;
    if (!parse_i2c_value(argv[1], mode_value) || mode_value < 0 || mode_value > 3)
    {
      return String("ERR invalid mode");
    }
    static const uint8_t mode_map[] = {SPI_MODE0, SPI_MODE1, SPI_MODE2, SPI_MODE3};
    spiHelperMode = mode_map[mode_value];
    return String("OK");
  }

  if (op == "FREQ")
  {
    if (argc != 2)
    {
      return String("ERR usage: FREQ <value>[HZ|KHZ|MHZ]");
    }

    uint32_t freq_value = 0;
    if (!parse_spi_frequency_value(argv[1], freq_value))
    {
      return String("ERR invalid frequency");
    }
    spiHelperFrequency = freq_value;
    return String("OK");
  }

  if (op == "RAW")
  {
    if (argc != 2)
    {
      return String("ERR usage: RAW ON");
    }

    String arg1 = argv[1];
    arg1.toUpperCase();
    if (arg1 == "ON" || arg1 == "1")
    {
      spiHelperRawMode = true;
      spiHelperRawBufferLen = 0;
      return String("OK raw=on");
    }
    return String("ERR usage: RAW ON");
  }

  if (op == "X" || op == "TX")
  {
    if (argc < 2)
    {
      return String("ERR usage: X <byte...>");
    }

    uint8_t tx[64];
    uint8_t rx[64];
    size_t len = 0;
    for (int i = 1; i < argc && len < sizeof(tx); ++i)
    {
      long byte_value = 0;
      if (!parse_i2c_value(argv[i], byte_value) || byte_value < 0 || byte_value > 0xFF)
      {
        return String("ERR invalid byte");
      }
      tx[len++] = (uint8_t)byte_value;
    }

    spi_helper_append_bytes("TX -> ", tx, len);
    spi_bridge_transfer_bytes(tx, rx, len);
    return format_i2c_bytes(rx, len);
  }

  return String("ERR unknown command");
}

static String handle_spi_command_batch(const String &command_batch)
{
  String remaining = command_batch;
  String combined;

  while (remaining.length() > 0)
  {
    int separator = remaining.indexOf(';');
    String command;
    if (separator >= 0)
    {
      command = remaining.substring(0, separator);
      remaining = remaining.substring(separator + 1);
    }
    else
    {
      command = remaining;
      remaining = "";
    }

    command.trim();
    if (command.length() == 0)
    {
      continue;
    }

    spi_helper_append_text("TX -> ", command);
    String response = handle_spi_command_line(command);

    if (!combined.isEmpty())
    {
      combined += "\r\n";
    }
    combined += response;
    spi_helper_append_text("RX <- ", response);
  }

  if (combined.isEmpty())
  {
    return String("ERR empty command");
  }

  return combined;
}

static void restore_internal_i2c_bus(void)
{
  // Internal devices stay on Wire for the whole runtime.
}

static void begin_external_i2c_bus(void)
{
  Wire1.begin(EXTERNAL_I2C_SDA, EXTERNAL_I2C_SCL);
}

static bool parse_i2c_value(const char *token, long &value)
{
  if (token == NULL || *token == '\0')
  {
    return false;
  }

  char *end = nullptr;
  value = strtol(token, &end, 0);
  return end != token && *end == '\0';
}

static bool parse_spi_frequency_value(const char *token, uint32_t &value)
{
  if (token == NULL || *token == '\0')
  {
    return false;
  }

  String freq_token = token;
  freq_token.trim();
  if (freq_token.isEmpty())
  {
    return false;
  }

  String normalized = freq_token;
  normalized.toUpperCase();

  double multiplier = 1.0;
  if (normalized.endsWith("MHZ"))
  {
    normalized.remove(normalized.length() - 3);
    multiplier = 1000000.0;
  }
  else if (normalized.endsWith("KHZ"))
  {
    normalized.remove(normalized.length() - 3);
    multiplier = 1000.0;
  }
  else if (normalized.endsWith("HZ"))
  {
    normalized.remove(normalized.length() - 2);
  }

  normalized.trim();
  if (normalized.isEmpty())
  {
    return false;
  }

  char number_buffer[32];
  normalized.toCharArray(number_buffer, sizeof(number_buffer));
  char *end = nullptr;
  double parsed = strtod(number_buffer, &end);
  if (end == number_buffer || *end != '\0')
  {
    return false;
  }

  double result = parsed * multiplier;
  if (result < 1000.0 || result > 40000000.0)
  {
    return false;
  }

  value = (uint32_t)(result + 0.5);
  return true;
}

static String format_i2c_bytes(const uint8_t *data, size_t len)
{
  String result;
  for (size_t i = 0; i < len; ++i)
  {
    if (i > 0)
    {
      result += ' ';
    }

    char byte_text[6];
    snprintf(byte_text, sizeof(byte_text), "0x%02X", data[i]);
    result += byte_text;
  }
  return result;
}

static void i2c_helper_reset_command_mode(void)
{
  i2cHelperCommandBuffer = "";
  i2c_helper_reset_raw_mode();
}

static void spi_helper_reset_command_mode(void)
{
  spiHelperCommandBuffer = "";
  spiHelperRawMode = false;
  spiHelperRawBufferLen = 0;
  spiHelperRawLastByteMs = 0;
}

static String format_i2c_sniff_event(const I2cSniffEvent &event)
{
  String line = "I2C ";
  char addr_text[8];
  snprintf(addr_text, sizeof(addr_text), "0x%02X", event.address);
  line += addr_text;
  line += event.read ? " R" : " W";

  if (event.dataLen > 0)
  {
    line += ' ';
    line += format_i2c_bytes(event.data, event.dataLen);
  }

  if (event.anyNack)
  {
    line += " NACK";
  }
  if (event.overflow)
  {
    line += " ...";
  }

  return line;
}

static void IRAM_ATTR i2c_listen_reset_transaction_locked(void)
{
  i2cListenTransactionActive = false;
  i2cListenAddressCaptured = false;
  i2cListenRead = false;
  i2cListenAnyNack = false;
  i2cListenOverflow = false;
  i2cListenAddress = 0;
  i2cListenCurrentByte = 0;
  i2cListenBitCount = 0;
  i2cListenAwaitingAck = false;
  i2cListenDataLen = 0;
}

static void IRAM_ATTR i2c_listen_queue_transaction_locked(void)
{
  if (!i2cListenAddressCaptured)
  {
    i2c_listen_reset_transaction_locked();
    return;
  }

  uint8_t next = (uint8_t)((i2cListenQueueWrite + 1U) % I2C_LISTEN_QUEUE_DEPTH);
  if (next == i2cListenQueueRead)
  {
    i2cListenDroppedEvents++;
    i2c_listen_reset_transaction_locked();
    return;
  }

  I2cSniffEvent &event = i2cListenQueue[i2cListenQueueWrite];
  event.address = i2cListenAddress;
  event.read = i2cListenRead;
  event.anyNack = i2cListenAnyNack;
  event.overflow = i2cListenOverflow;
  event.dataLen = i2cListenDataLen;
  for (uint8_t i = 0; i < i2cListenDataLen; ++i)
  {
    event.data[i] = i2cListenData[i];
  }

  i2cListenQueueWrite = next;
  i2c_listen_reset_transaction_locked();
}

static void IRAM_ATTR i2c_sda_change_isr(void)
{
  if (!i2cListenEnabled)
  {
    return;
  }

  bool sdaHigh = gpio_get_level((gpio_num_t)EXTERNAL_I2C_SDA) != 0;
  bool sclHigh = gpio_get_level((gpio_num_t)EXTERNAL_I2C_SCL) != 0;

  portENTER_CRITICAL_ISR(&i2cListenMux);
  bool previous = i2cListenPrevSdaHigh;
  i2cListenPrevSdaHigh = sdaHigh;

  if (sclHigh && previous && !sdaHigh)
  {
    if (i2cListenTransactionActive && i2cListenAddressCaptured)
    {
      i2c_listen_queue_transaction_locked();
    }

    i2c_listen_reset_transaction_locked();
    i2cListenTransactionActive = true;
  }
  else if (sclHigh && !previous && sdaHigh)
  {
    if (i2cListenTransactionActive)
    {
      i2c_listen_queue_transaction_locked();
    }
  }
  portEXIT_CRITICAL_ISR(&i2cListenMux);
}

static void IRAM_ATTR i2c_scl_rising_isr(void)
{
  if (!i2cListenEnabled)
  {
    return;
  }

  bool sdaHigh = gpio_get_level((gpio_num_t)EXTERNAL_I2C_SDA) != 0;

  portENTER_CRITICAL_ISR(&i2cListenMux);
  if (!i2cListenTransactionActive)
  {
    portEXIT_CRITICAL_ISR(&i2cListenMux);
    return;
  }

  if (!i2cListenAwaitingAck)
  {
    i2cListenCurrentByte = (uint8_t)((i2cListenCurrentByte << 1) | (sdaHigh ? 1 : 0));
    i2cListenBitCount++;

    if (i2cListenBitCount >= 8)
    {
      if (!i2cListenAddressCaptured)
      {
        i2cListenAddress = (uint8_t)(i2cListenCurrentByte >> 1);
        i2cListenRead = (i2cListenCurrentByte & 0x01U) != 0;
        i2cListenAddressCaptured = true;
      }
      else if (i2cListenDataLen < I2C_LISTEN_MAX_BYTES)
      {
        i2cListenData[i2cListenDataLen++] = i2cListenCurrentByte;
      }
      else
      {
        i2cListenOverflow = true;
      }

      i2cListenCurrentByte = 0;
      i2cListenBitCount = 0;
      i2cListenAwaitingAck = true;
    }
  }
  else
  {
    if (sdaHigh)
    {
      i2cListenAnyNack = true;
    }
    i2cListenAwaitingAck = false;
  }

  portEXIT_CRITICAL_ISR(&i2cListenMux);
}

static void start_i2c_listener(void)
{
  if (i2cListenInterruptsAttached)
  {
    stop_i2c_listener();
  }
  Wire1.end();
  pinMode(EXTERNAL_I2C_SDA, INPUT_PULLUP);
  pinMode(EXTERNAL_I2C_SCL, INPUT_PULLUP);

  portENTER_CRITICAL(&i2cListenMux);
  i2cListenQueueWrite = 0;
  i2cListenQueueRead = 0;
  i2cListenDroppedEvents = 0;
  i2cListenPrevSdaHigh = gpio_get_level((gpio_num_t)EXTERNAL_I2C_SDA) != 0;
  i2c_listen_reset_transaction_locked();
  i2cListenEnabled = true;
  portEXIT_CRITICAL(&i2cListenMux);

  attachInterrupt(digitalPinToInterrupt(EXTERNAL_I2C_SDA), i2c_sda_change_isr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(EXTERNAL_I2C_SCL), i2c_scl_rising_isr, RISING);
  i2cListenInterruptsAttached = true;
}

static void stop_i2c_listener(void)
{
  portENTER_CRITICAL(&i2cListenMux);
  i2cListenEnabled = false;
  i2c_listen_reset_transaction_locked();
  i2cListenQueueWrite = 0;
  i2cListenQueueRead = 0;
  portEXIT_CRITICAL(&i2cListenMux);

  if (i2cListenInterruptsAttached)
  {
    detachInterrupt(digitalPinToInterrupt(EXTERNAL_I2C_SDA));
    detachInterrupt(digitalPinToInterrupt(EXTERNAL_I2C_SCL));
    i2cListenInterruptsAttached = false;
  }
}

static void stop_i2c_backend(void)
{
  if (i2cActiveMode == I2cTransportMode::Listen)
  {
    stop_i2c_listener();
  }
  else if (i2cActiveMode == I2cTransportMode::Bridge)
  {
    Wire1.end();
    pinMode(EXTERNAL_I2C_SDA, INPUT_PULLUP);
    pinMode(EXTERNAL_I2C_SCL, INPUT_PULLUP);
    restore_internal_i2c_bus();
  }

  i2cActiveMode = I2cTransportMode::None;
  i2c_helper_reset_command_mode();
}

static void stop_spi_backend(bool restoreDebugOutput)
{
  if (!spiHelperBridgeRunning && !spiBridgeStarted)
  {
    return;
  }

  String raw_flush = spi_helper_flush_raw_buffer();
  if (!raw_flush.isEmpty())
  {
    spi_helper_append_text("RX <- ", raw_flush);
  }

  spiHelperBridgeRunning = false;
  spiHelperBridgeStatusShown = false;
  spi_helper_reset_command_mode();
  spi_bridge_end_hardware();
  pinMode(SPI_BRIDGE_CS, INPUT_PULLUP);
  pinMode(SPI_BRIDGE_SCLK, INPUT_PULLUP);
  pinMode(SPI_BRIDGE_MISO, INPUT_PULLUP);
  pinMode(SPI_BRIDGE_MOSI, INPUT_PULLUP);

  if (restoreDebugOutput)
  {
    route_debug_output_to_usb();
  }
}

static void ensure_i2c_mode(I2cTransportMode mode)
{
  if (mode == i2cActiveMode)
  {
    return;
  }

  stop_i2c_backend();
  if (mode == I2cTransportMode::Bridge)
  {
    begin_external_i2c_bus();
  }
  else if (mode == I2cTransportMode::Listen)
  {
    start_i2c_listener();
  }
  i2cActiveMode = mode;
}

static bool pop_i2c_listener_event(I2cSniffEvent &event)
{
  bool hasEvent = false;
  portENTER_CRITICAL(&i2cListenMux);
  if (i2cListenQueueRead != i2cListenQueueWrite)
  {
    event = i2cListenQueue[i2cListenQueueRead];
    i2cListenQueueRead = (uint8_t)((i2cListenQueueRead + 1U) % I2C_LISTEN_QUEUE_DEPTH);
    hasEvent = true;
  }
  portEXIT_CRITICAL(&i2cListenMux);
  return hasEvent;
}

static void drain_i2c_listener_events(UpperTransport transport, lv_obj_t *textarea)
{
  i2cHelperOutputTextArea = textarea;

  I2cSniffEvent event;
  while (pop_i2c_listener_event(event))
  {
    String line = format_i2c_sniff_event(event);
    i2c_helper_append_text("RX <- ", line);
    upper_transport_send_line(transport, line);
  }
}

static void i2c_bridge_flush_idle(UpperTransport transport, lv_obj_t *textarea)
{
  i2cHelperOutputTextArea = textarea;

  if (i2cHelperRawMode && i2cHelperRawBufferLen > 0 && millis() - i2cHelperRawLastByteMs >= 2)
  {
    String raw_flush = i2c_helper_flush_raw_buffer();
    if (!raw_flush.isEmpty())
    {
      i2c_helper_append_text("RX <- ", raw_flush);
      upper_transport_send_line(transport, raw_flush);
    }
  }
}

static void spi_bridge_flush_idle(UpperTransport transport, lv_obj_t *textarea)
{
  spiHelperOutputTextArea = textarea;

  if (spiHelperRawMode && spiHelperRawBufferLen > 0 && millis() - spiHelperRawLastByteMs >= SPI_RAW_FLUSH_IDLE_MS)
  {
    String response = spi_helper_flush_raw_buffer();
    if (!response.isEmpty())
    {
      spi_helper_append_text("RX <- ", response);
      upper_transport_send_line(transport, response);
    }
  }
}

static void i2c_bridge_process_bytes(const uint8_t *data, size_t len, UpperTransport transport, lv_obj_t *textarea)
{
  if (data == NULL || len == 0)
  {
    return;
  }

  i2cHelperOutputTextArea = textarea;

  for (size_t i = 0; i < len; ++i)
  {
    char c = (char)data[i];

    if (i2cHelperRawMode)
    {
      if (i2cHelperRawBufferLen < sizeof(i2cHelperRawBuffer))
      {
        i2cHelperRawBuffer[i2cHelperRawBufferLen++] = (uint8_t)c;
      }
      i2cHelperRawLastByteMs = millis();

      if (i2cHelperRawBufferLen >= sizeof(i2cHelperRawBuffer))
      {
        String raw_flush = i2c_helper_flush_raw_buffer();
        if (!raw_flush.isEmpty())
        {
          i2c_helper_append_text("RX <- ", raw_flush);
          upper_transport_send_line(transport, raw_flush);
        }
      }
      continue;
    }

    if (c == '\r')
    {
      continue;
    }

    if (c == '\n')
    {
      String command = i2cHelperCommandBuffer;
      i2cHelperCommandBuffer = "";
      command.trim();
      if (command.length() == 0)
      {
        continue;
      }

      String response = handle_i2c_command_batch(command);
      upper_transport_send_line(transport, response);
      continue;
    }

    if (i2cHelperCommandBuffer.length() < 240)
    {
      i2cHelperCommandBuffer += c;
    }
  }
}

static void spi_bridge_process_bytes(const uint8_t *data, size_t len, UpperTransport transport, lv_obj_t *textarea)
{
  if (data == NULL || len == 0)
  {
    return;
  }

  spiHelperOutputTextArea = textarea;

  for (size_t i = 0; i < len; ++i)
  {
    char c = (char)data[i];

    if (spiHelperRawMode)
    {
      if (spiHelperRawBufferLen < sizeof(spiHelperRawBuffer))
      {
        spiHelperRawBuffer[spiHelperRawBufferLen++] = (uint8_t)c;
      }
      spiHelperRawLastByteMs = millis();
      if (spiHelperRawBufferLen >= sizeof(spiHelperRawBuffer))
      {
        String response = spi_helper_flush_raw_buffer();
        if (!response.isEmpty())
        {
          spi_helper_append_text("RX <- ", response);
          upper_transport_send_line(transport, response);
        }
      }
      continue;
    }

    if (c == '\r')
    {
      continue;
    }

    if (c == '\n')
    {
      String command = spiHelperCommandBuffer;
      spiHelperCommandBuffer = "";
      command.trim();
      if (command.length() == 0)
      {
        continue;
      }

      String response = handle_spi_command_batch(command);
      upper_transport_send_line(transport, response);
      continue;
    }

    if (spiHelperCommandBuffer.length() < 240)
    {
      spiHelperCommandBuffer += c;
    }
  }
}

static void i2c_helper_append_bytes(const char *prefix, const uint8_t *data, size_t len)
{
  String text = format_i2c_bytes(data, len);
  lv_obj_t *target = i2cHelperOutputTextArea != NULL ? i2cHelperOutputTextArea : i2c_extarea;
  append_directional_bytes_to_ui(target, prefix, (const uint8_t *)text.c_str(), text.length());
}

static void i2c_helper_reset_raw_mode(void)
{
  i2cHelperRawMode = false;
  i2cHelperRawBufferLen = 0;
  i2cHelperRawLastByteMs = 0;
}

static String i2c_helper_flush_raw_buffer(void)
{
  if (i2cHelperRawBufferLen == 0)
  {
    return String();
  }

  if (i2cHelperCurrentAddress < 0 || i2cHelperCurrentAddress > 0x7F)
  {
    i2cHelperRawBufferLen = 0;
    return String("ERR current address not set");
  }

  i2c_helper_append_bytes("TX -> ", i2cHelperRawBuffer, i2cHelperRawBufferLen);

  Wire1.beginTransmission((uint8_t)i2cHelperCurrentAddress);
  Wire1.write(i2cHelperRawBuffer, i2cHelperRawBufferLen);
  uint8_t err = Wire1.endTransmission();
  i2cHelperRawBufferLen = 0;

  if (err == 0)
  {
    return String();
  }
  return String("ERR ") + String(err);
}

static String handle_i2c_command_line(const String &command_line)
{
  char buffer[256];
  command_line.toCharArray(buffer, sizeof(buffer));

  char *argv[64];
  int argc = 0;
  char *token = strtok(buffer, " \t,");
  while (token != NULL && argc < (int)(sizeof(argv) / sizeof(argv[0])))
  {
    argv[argc++] = token;
    token = strtok(NULL, " \t,");
  }

  if (argc == 0)
  {
    return String("ERR empty command");
  }

  String op = argv[0];
  op.toUpperCase();

  begin_external_i2c_bus();

  if (op == "SCAN")
  {
    String result;
    for (int addr = 1; addr < 127; ++addr)
    {
      Wire1.beginTransmission((uint8_t)addr);
      uint8_t err = Wire1.endTransmission();
      if (err == 0)
      {
        if (!result.isEmpty())
        {
          result += ' ';
        }
        char addr_text[6];
        snprintf(addr_text, sizeof(addr_text), "0x%02X", addr);
        result += addr_text;
      }
    }
    return result.isEmpty() ? String("NONE") : result;
  }

  if (op == "W")
  {
    if (argc < 3)
    {
      return String("ERR usage: W <addr> <byte...>");
    }

    long addr_value = 0;
    if (!parse_i2c_value(argv[1], addr_value) || addr_value < 0 || addr_value > 0x7F)
    {
      return String("ERR invalid address");
    }
    i2cHelperCurrentAddress = (int)addr_value;

    Wire1.beginTransmission((uint8_t)addr_value);
    for (int i = 2; i < argc; ++i)
    {
      long byte_value = 0;
      if (!parse_i2c_value(argv[i], byte_value) || byte_value < 0 || byte_value > 0xFF)
      {
        return String("ERR invalid byte");
      }
      Wire1.write((uint8_t)byte_value);
    }

    uint8_t err = Wire1.endTransmission();
    return err == 0 ? String("OK") : (String("ERR ") + String(err));
  }

  if (op == "R")
  {
    if (i2cHelperCurrentAddress < 0)
    {
      return String("ERR current address not set");
    }

    long reg_value = 0;
    long read_len = 1;

    if (argc == 2)
    {
      if (!parse_i2c_value(argv[1], reg_value) || reg_value < 0 || reg_value > 0xFF)
      {
        return String("ERR invalid register");
      }
    }
    else if (argc == 3)
    {
      if (!parse_i2c_value(argv[1], reg_value) || reg_value < 0 || reg_value > 0xFF)
      {
        return String("ERR invalid register");
      }
      if (!parse_i2c_value(argv[2], read_len) || read_len < 1 || read_len > 64)
      {
        return String("ERR invalid read length");
      }
    }
    else
    {
      return String("ERR usage: R <reg> [len]");
    }

    Wire1.beginTransmission((uint8_t)i2cHelperCurrentAddress);
    Wire1.write((uint8_t)reg_value);
    uint8_t err = Wire1.endTransmission(false);
    if (err != 0)
    {
      return String("ERR ") + String(err);
    }

    uint8_t data[64];
    size_t actual = Wire1.requestFrom((uint8_t)i2cHelperCurrentAddress, (size_t)read_len, true);
    for (size_t i = 0; i < actual && Wire1.available(); ++i)
    {
      data[i] = (uint8_t)Wire1.read();
    }

    return actual > 0 ? format_i2c_bytes(data, actual) : String("NONE");
  }

  if (op == "T")
  {
    if (argc < 3)
    {
      return String("ERR usage: T <addr> <read_len> [write_byte...]");
    }

    long addr_value = 0;
    long read_len = 0;
    if (!parse_i2c_value(argv[1], addr_value) || addr_value < 0 || addr_value > 0x7F)
    {
      return String("ERR invalid address");
    }
    i2cHelperCurrentAddress = (int)addr_value;
    if (!parse_i2c_value(argv[2], read_len) || read_len < 0 || read_len > 64)
    {
      return String("ERR invalid read length");
    }

    Wire1.beginTransmission((uint8_t)addr_value);
    for (int i = 3; i < argc; ++i)
    {
      long byte_value = 0;
      if (!parse_i2c_value(argv[i], byte_value) || byte_value < 0 || byte_value > 0xFF)
      {
        return String("ERR invalid byte");
      }
      Wire1.write((uint8_t)byte_value);
    }

    uint8_t err = Wire1.endTransmission(false);
    if (err != 0)
    {
      return String("ERR ") + String(err);
    }

    uint8_t data[64];
    size_t actual = Wire1.requestFrom((uint8_t)addr_value, (size_t)read_len, true);
    for (size_t i = 0; i < actual && Wire1.available(); ++i)
    {
      data[i] = (uint8_t)Wire1.read();
    }

    return actual > 0 ? format_i2c_bytes(data, actual) : String("NONE");
  }

  if (op == "HELP")
  {
    return String("HELP | A <dev_addr> | SCAN | W <dev_addr> <byte...> | R <reg> [len] | T <dev_addr> <read_len> [write_byte...] | RAW <dev_addr>|RAW ON|RAW OFF");
  }

  if (op == "A" || op == "ADDR")
  {
    if (argc != 2)
    {
      return String("ERR usage: A <addr>");
    }

    long addr_value = 0;
    if (!parse_i2c_value(argv[1], addr_value) || addr_value < 0 || addr_value > 0x7F)
    {
      return String("ERR invalid address");
    }
    i2cHelperCurrentAddress = (int)addr_value;
    Wire1.beginTransmission((uint8_t)i2cHelperCurrentAddress);
    uint8_t err = Wire1.endTransmission();
    char result[48];
    if (err == 0)
    {
      snprintf(result, sizeof(result), "OK addr=0x%02X ACK", i2cHelperCurrentAddress);
    }
    else if (err == 2)
    {
      snprintf(result, sizeof(result), "OK addr=0x%02X NOACK", i2cHelperCurrentAddress);
    }
    else
    {
      snprintf(result, sizeof(result), "OK addr=0x%02X ERR=%u", i2cHelperCurrentAddress, err);
    }
    return String(result);
  }

  if (op == "RAW")
  {
    if (argc == 2)
    {
      String arg1 = argv[1];
      arg1.toUpperCase();

      if (arg1 == "OFF" || arg1 == "0")
      {
        i2c_helper_reset_raw_mode();
        return String("OK raw=off");
      }
      if (arg1 == "ON" || arg1 == "1")
      {
        if (i2cHelperCurrentAddress < 0)
        {
          return String("ERR current address not set");
        }
        i2cHelperRawMode = true;
        i2cHelperRawBufferLen = 0;
        return String("OK raw=on");
      }

      long addr_value = 0;
      if (!parse_i2c_value(argv[1], addr_value) || addr_value < 0 || addr_value > 0x7F)
      {
        return String("ERR invalid address");
      }
      i2cHelperCurrentAddress = (int)addr_value;
      i2cHelperRawMode = true;
      i2cHelperRawBufferLen = 0;
      char result[32];
      snprintf(result, sizeof(result), "OK raw=on addr=0x%02X", i2cHelperCurrentAddress);
      return String(result);
    }

    if (argc == 3)
    {
      String arg1 = argv[1];
      arg1.toUpperCase();
      if (arg1 != "ON")
      {
        return String("ERR usage: RAW <addr> | RAW ON [addr] | RAW OFF");
      }

      long addr_value = 0;
      if (!parse_i2c_value(argv[2], addr_value) || addr_value < 0 || addr_value > 0x7F)
      {
        return String("ERR invalid address");
      }
      i2cHelperCurrentAddress = (int)addr_value;
      i2cHelperRawMode = true;
      i2cHelperRawBufferLen = 0;
      char result[32];
      snprintf(result, sizeof(result), "OK raw=on addr=0x%02X", i2cHelperCurrentAddress);
      return String(result);
    }

    return String("ERR usage: RAW <addr> | RAW ON [addr] | RAW OFF");
  }

  return String("ERR unknown command");
}

static String handle_i2c_command_batch(const String &command_batch)
{
  String remaining = command_batch;
  String combined;

  while (remaining.length() > 0)
  {
    int separator = remaining.indexOf(';');
    String command;
    if (separator >= 0)
    {
      command = remaining.substring(0, separator);
      remaining = remaining.substring(separator + 1);
    }
    else
    {
      command = remaining;
      remaining = "";
    }

    command.trim();
    if (command.length() == 0)
    {
      continue;
    }

    i2c_helper_append_text("TX -> ", command);
    String response = handle_i2c_command_line(command);

    if (!combined.isEmpty())
    {
      combined += "\r\n";
    }
    combined += response;
    i2c_helper_append_text("RX <- ", response);
  }

  if (combined.isEmpty())
  {
    return String("ERR empty command");
  }

  return combined;
}

static void uart_helper_start_bridge(long baud)
{
  begin_usb_logging_if_needed();
  uartHelperBridgeStatusShown = false;

  if (!uartHelperBridgeRunning)
  {
    discard_usb_serial_input();
    discard_serial_input();
    ble_clear_rx_queue();
    if (i2cActiveMode != I2cTransportMode::None && i2cscan_flag == 0 && !ble_uses_i2c_backend())
    {
      stop_i2c_backend();
    }
    if (spiHelperBridgeRunning && spi_bridge_flag == 0 && !ble_uses_spi_backend())
    {
      stop_spi_backend(false);
    }
    uartHelperBridgeRunning = true;
    uartHelperBridgeStatusShown = false;
    APP_LOGI("uart", "bridge started, logs suspended\r\n");
    app_log_suspend();
  }

  if (baud <= 0)
  {
    baud = currentBaudRate > 0 ? currentBaudRate : 115200;
  }

  if (uartHelperBridgeBaud != baud)
  {
    Serial.updateBaudRate(baud);
    uartHelperBridgeBaud = baud;
    currentBaudRate = baud;
    save_persistent_settings();
    uartHelperBridgeStatusShown = false;
  }

  if (!uartHelperBridgeStatusShown)
  {
    char status[96];
    snprintf(status, sizeof(status), "USB <-> UART0 bridge active @ %ld baud", baud);
    uart_helper_set_status(status, true);
    uartHelperBridgeStatusShown = true;
    APP_LOGI("uart", "bridge active @ %ld baud\r\n", baud);
  }
}

static void uart_helper_stop_bridge(void)
{
  stop_uart_bridge_backend(true);
  APP_LOGI("uart", "bridge stopped\r\n");

  if (uart_extarea != NULL && lv_obj_is_valid(uart_extarea))
  {
    lv_textarea_set_text(uart_extarea, "USB <-> UART0 bridge closed.\n");
  }
}

static void stop_uart_bridge_backend(bool restoreDebugOutput)
{
  uartHelperBridgeRunning = false;
  uartHelperBridgeStatusShown = false;
  uartHelperBridgeBaud = 0;

  if (restoreDebugOutput)
  {
    route_debug_output_to_usb();
  }
}

static void uart_helper_pump_bridge(void)
{
  uint8_t buffer[64];
  bool usbConnected = uartHelperUsbStarted && (bool)USBSerial;

  if (usbConnected != uartHelperUsbConnected)
  {
    uartHelperUsbConnected = usbConnected;
    uart_helper_set_status(usbConnected ? "[USB] Host connected" : "[USB] Host disconnected", false);
    APP_LOGI("uart", "usb host %s\r\n", usbConnected ? "connected" : "disconnected");
  }

  while (uartHelperUsbStarted && USBSerial.available() > 0 && Serial.availableForWrite() > 0)
  {
    size_t chunk = (size_t)USBSerial.available();
    if (chunk > sizeof(buffer))
    {
      chunk = sizeof(buffer);
    }

    chunk = USBSerial.read(buffer, chunk);
    if (chunk == 0)
    {
      break;
    }

    Serial.write(buffer, chunk);
    append_directional_bytes_to_ui(uart_extarea, "TX -> ", buffer, chunk);
  }

  while (Serial.available() > 0)
  {
    size_t chunk = (size_t)Serial.available();
    if (chunk > sizeof(buffer))
    {
      chunk = sizeof(buffer);
    }

    chunk = Serial.read(buffer, chunk);
    if (chunk == 0)
    {
      break;
    }

    append_directional_bytes_to_ui(uart_extarea, "RX <- ", buffer, chunk);

    if (uartHelperUsbStarted)
    {
      size_t offset = 0;
      while (offset < chunk)
      {
        int usb_space = USBSerial.availableForWrite();
        if (usb_space <= 0)
        {
          break;
        }

        size_t to_write = chunk - offset;
        if (to_write > (size_t)usb_space)
        {
          to_write = (size_t)usb_space;
        }

        size_t written = USBSerial.write(buffer + offset, to_write);
        if (written == 0)
        {
          break;
        }
        offset += written;
      }
    }
  }
}
#endif

BLEServer *pServer = NULL;            // BLEServer指针pServer
BLECharacteristic *pTxCharacteristic; // BLECharacteristic指针 pTxCharacteristic
BLECharacteristic *pRxCharacteristic; // BLECharacteristic指针 pRxCharacteristic
bool deviceConnected = false;         // 本次连接状态
bool oldDeviceConnected = false;      // 上次连接状态
uint8_t txValue = 0;

class MyServerCallbacks : public BLEServerCallbacks // BLE连接回调函数
{
  void onConnect(BLEServer *pServer)
  {
    deviceConnected = true;
    APP_LOGI("ble", "client connected\r\n");
  };

  void onDisconnect(BLEServer *pServer)
  {
    deviceConnected = false;
    APP_LOGI("ble", "client disconnected\r\n");
  }
};

static void ble_notify_bytes(const uint8_t *data, size_t len)
{
  if (!deviceConnected || pTxCharacteristic == NULL || data == NULL || len == 0)
  {
    return;
  }

  size_t offset = 0;
  while (offset < len)
  {
    size_t notify_len = len - offset;
    if (notify_len > 20)
    {
      notify_len = 20;
    }

    pTxCharacteristic->setValue(const_cast<uint8_t *>(data + offset), notify_len);
    pTxCharacteristic->notify();
    offset += notify_len;
    delay(5);
  }
}

static void upper_transport_send_line(UpperTransport transport, const String &text)
{
  if (transport == UpperTransport::Usb)
  {
    if (uartHelperUsbStarted)
    {
      USBSerial.print(text);
      USBSerial.print("\r\n");
    }
    return;
  }

  ble_notify_bytes((const uint8_t *)text.c_str(), text.length());
  static const uint8_t newline_bytes[] = {'\r', '\n'};
  ble_notify_bytes(newline_bytes, sizeof(newline_bytes));
}

static void ble_queue_rx_bytes(const uint8_t *data, size_t len)
{
  if (data == NULL || len == 0)
  {
    return;
  }

  portENTER_CRITICAL(&bleRxMux);
  for (size_t i = 0; i < len; ++i)
  {
    size_t next = (bleRxHead + 1U) % sizeof(bleRxQueue);
    if (next == bleRxTail)
    {
      break;
    }
    bleRxQueue[bleRxHead] = data[i];
    bleRxHead = next;
  }
  portEXIT_CRITICAL(&bleRxMux);
}

static size_t ble_dequeue_rx_bytes(uint8_t *data, size_t maxLen)
{
  if (data == NULL || maxLen == 0)
  {
    return 0;
  }

  size_t count = 0;
  portENTER_CRITICAL(&bleRxMux);
  while (bleRxTail != bleRxHead && count < maxLen)
  {
    data[count++] = bleRxQueue[bleRxTail];
    bleRxTail = (bleRxTail + 1U) % sizeof(bleRxQueue);
  }
  portEXIT_CRITICAL(&bleRxMux);
  return count;
}

static void ble_clear_rx_queue(void)
{
  portENTER_CRITICAL(&bleRxMux);
  bleRxHead = 0;
  bleRxTail = 0;
  portEXIT_CRITICAL(&bleRxMux);
}

static void stop_ble_bridge_backend(void)
{
  if (!bleBridgeRunning)
  {
    return;
  }

  BLEDevice::deinit(true);
  pServer = NULL;
  pTxCharacteristic = NULL;
  pRxCharacteristic = NULL;
  deviceConnected = false;
  oldDeviceConnected = false;
  bleBridgeRunning = false;
  bleUsbPassthroughActive = false;

  if (i2cActiveMode != I2cTransportMode::None && i2cscan_flag == 0)
  {
    stop_i2c_backend();
    i2cHelperBridgeRunning = false;
  }

  if (spiHelperBridgeRunning && spi_bridge_flag == 0)
  {
    spi_helper_reset_command_mode();
    spiHelperBridgeRunning = false;
    spi_bridge_end_hardware();
  }

  route_debug_output_to_usb();
  APP_LOGI("ble", "bridge stopped\r\n");
}

static void apply_ble_transport_bytes(const uint8_t *data, size_t len, BleProtocolMode mode, lv_obj_t *textarea, UpperTransport transport)
{
  if (data == NULL || len == 0)
  {
    return;
  }

  switch (mode)
  {
  case BleProtocolMode::Uart:
    Serial.write(data, len);
    break;
  case BleProtocolMode::I2cBridge:
    ensure_i2c_mode(I2cTransportMode::Bridge);
    i2c_bridge_process_bytes(data, len, transport, textarea);
    break;
  case BleProtocolMode::I2cListen:
    i2cHelperOutputTextArea = textarea;
    i2c_helper_append_text("RX <- ", "ERR listen mode");
    upper_transport_send_line(transport, "ERR listen mode");
    break;
  case BleProtocolMode::Spi:
    if (i2cActiveMode != I2cTransportMode::None)
    {
      stop_i2c_backend();
    }
    if (!spiHelperBridgeRunning)
    {
      spiHelperBridgeRunning = true;
      spi_bridge_begin_hardware();
    }
    spi_bridge_process_bytes(data, len, transport, textarea);
    break;
  }
}

static void discard_usb_serial_input(void)
{
#if ARDUINO_USB_MODE && !ARDUINO_USB_CDC_ON_BOOT
  if (!uartHelperUsbStarted)
  {
    return;
  }

  while (USBSerial.available() > 0)
  {
    USBSerial.read();
  }
#endif
}

static void discard_serial_input(void)
{
  while (Serial.available() > 0)
  {
    Serial.read();
  }
}

static String get_dropdown_selected_text(lv_obj_t *dropdown)
{
  if (dropdown == NULL || !lv_obj_is_valid(dropdown))
  {
    return String();
  }

  char buffer[32];
  lv_dropdown_get_selected_str(dropdown, buffer, sizeof(buffer));
  return String(buffer);
}

static BleProtocolMode get_ble_protocol_mode(long *selectedBaud)
{
  String selection = get_dropdown_selected_text(wireless_uart_list);
  selection.trim();

  long baud = selection.toInt();
  if (baud > 0)
  {
    if (selectedBaud != nullptr)
    {
      *selectedBaud = baud;
    }
    return BleProtocolMode::Uart;
  }

  if (selection.equalsIgnoreCase("I2C Bridge"))
  {
    return BleProtocolMode::I2cBridge;
  }
  if (selection.equalsIgnoreCase("I2C Listen"))
  {
    return BleProtocolMode::I2cListen;
  }
  return BleProtocolMode::Spi;
}

static I2cTransportMode get_i2c_page_mode(void)
{
  String selection = get_dropdown_selected_text(i2c_mode_list);
  if (selection.equalsIgnoreCase("Listen"))
  {
    return I2cTransportMode::Listen;
  }
  return I2cTransportMode::Bridge;
}

static bool ble_uses_i2c_backend(void)
{
  if (BluetoothSerial_flag == 0)
  {
    return false;
  }

  BleProtocolMode mode = get_ble_protocol_mode(nullptr);
  return mode == BleProtocolMode::I2cBridge || mode == BleProtocolMode::I2cListen;
}

static bool ble_uses_spi_backend(void)
{
  if (BluetoothSerial_flag == 0)
  {
    return false;
  }

  return get_ble_protocol_mode(nullptr) == BleProtocolMode::Spi;
}

class MyCallbacks : public BLECharacteristicCallbacks // BLE鎺ユ敹鍥炶皟鍑芥暟
{
  void onWrite(BLECharacteristic *pCharacteristic)
  {
    std::string rxValue = pCharacteristic->getValue();

    if (rxValue.length() > 0)
    {
      ble_queue_rx_bytes((const uint8_t *)rxValue.data(), rxValue.length());
    }
  }
};

void mcp4017_init() // 数字电位器初始化
{
  Wire.beginTransmission(0x2F);
  Wire.write(power_boot_preset);
  Wire.endTransmission();
  mcp4107_value = power_boot_preset;
}

static void apply_mcp4107_value(int value)
{
  mcp4107_value = constrain(value, 0x01, 0x7E);
  Wire.beginTransmission(0x2F);
  Wire.write(mcp4107_value);
  Wire.endTransmission();
}

void mcp4017_task() // 数字电位器任务
{
  if (mcp4107_flag == 1)
  {
    apply_mcp4107_value(mcp4107_target_value);
    mcp4107_flag = 0;
  }
  if (mcp4107_flag == 2)
  {
    apply_mcp4107_value(mcp4107_value - 1);
    mcp4107_flag = 0;
  }

  if (mcp4107_flag == 3)
  {
    apply_mcp4107_value(mcp4107_value + 1);
    mcp4107_flag = 0;
  }
}

void buzzer_task() // 蜂鸣器任务
{
  if (!buzzer_ledc_ready)
  {
    return;
  }

  float volume = constrain(buzzer_volume_percent, 0.0f, 100.0f);
  if (volume <= 0.0f)
  {
    ledcWrite(1, 0);
    buzzer_feedback_active = false;
    buzzer_feedback_end_ms = 0;
    return;
  }

  if (buzzer_feedback_active)
  {
    return;
  }

  uint32_t duty_value = (uint32_t)((volume / 100.0f) * 255.0f + 0.5f);
  ledcWrite(1, duty_value);
  buzzer_feedback_active = true;
  buzzer_feedback_end_ms = millis() + BUZZER_FEEDBACK_DURATION_MS;
}

static void buzzer_update_task(void)
{
  if (!buzzer_ledc_ready || !buzzer_feedback_active)
  {
    return;
  }

  if ((long)(buzzer_feedback_end_ms - millis()) <= 0)
  {
    ledcWrite(1, 0);
    buzzer_feedback_active = false;
    buzzer_feedback_end_ms = 0;
  }
}

static bool configure_pwm_channel(uint8_t channel, uint32_t freq, uint8_t &resolution_bits)
{
  if (freq == 0)
  {
    return false;
  }

  for (int bits = LEDC_TIMER_14_BIT; bits >= LEDC_TIMER_1_BIT; --bits)
  {
    uint32_t actual_freq = ledcSetup(channel, freq, bits);
    if (actual_freq > 0)
    {
      resolution_bits = bits;
      return true;
    }
  }

  resolution_bits = 0;
  return false;
}

void pwm_task() // pwm输出任务
{

  if (pwm_flag == 1)
  {

    const char *freq_str = lv_textarea_get_text(fre);
    const char *duty_str = lv_textarea_get_text(duty);
    pwm_Freq = max(atoi(freq_str), 0);
    pwm_Duty = constrain(atoi(duty_str), 0, 100); // 限制占空比在 0-100 之间

    if (pwm_Freq != new_pwm_Freq || pwm_Duty != new_pwm_Duty)
    {
      uint8_t resolution_bits = 0;
      if (configure_pwm_channel(2, pwm_Freq, resolution_bits))
      {
        ledcAttachPin(5, 2); // 将引脚连接到通道2
        const uint32_t max_duty = (1U << resolution_bits) - 1U;
        const uint32_t duty_value = map(pwm_Duty, 0, 100, 0, max_duty);
        ledcWrite(2, duty_value); // 通道2输出
        pwm_ledc_ready = true;
      }
      else
      {
        pwm_ledc_ready = false;
      }

      new_pwm_Freq = pwm_Freq;
      new_pwm_Duty = pwm_Duty;
    }
  }

  if (pwm_flag == 0)
  {
    new_pwm_Freq = 0;
    new_pwm_Duty = 0;
    if (pwm_ledc_ready)
    {
      ledcWrite(2, 0);
    }
  }
}

void i2cscan_task() // I2C扫描任务
{
#if ARDUINO_USB_MODE && !ARDUINO_USB_CDC_ON_BOOT
  I2cTransportMode desiredMode = i2cscan_flag == 1 ? get_i2c_page_mode() : I2cTransportMode::None;
  if (desiredMode == I2cTransportMode::None && ble_uses_i2c_backend())
  {
    BleProtocolMode bleMode = get_ble_protocol_mode(nullptr);
    desiredMode = bleMode == BleProtocolMode::I2cListen ? I2cTransportMode::Listen : I2cTransportMode::Bridge;
  }

  if (desiredMode == I2cTransportMode::None)
  {
    if (i2cHelperBridgeRunning)
    {
      stop_i2c_backend();
      discard_usb_serial_input();
      discard_serial_input();
      ble_clear_rx_queue();
      i2cHelperBridgeRunning = false;
      i2cHelperBridgeStatusShown = false;
      if (BluetoothSerial_flag == 0)
      {
        route_debug_output_to_usb();
      }
      if (i2cscan_flag != 1 && i2c_extarea != NULL && lv_obj_is_valid(i2c_extarea))
      {
        lv_textarea_set_text(i2c_extarea, "USB <-> I2C bridge closed.\n");
      }
      APP_LOGI("i2c", "bridge stopped\r\n");
    }
    return;
  }

  begin_usb_logging_if_needed();
  if (!i2cHelperBridgeRunning)
  {
    discard_usb_serial_input();
    discard_serial_input();
    ble_clear_rx_queue();
    if (uartHelperBridgeRunning && uart_helper_flag == 0)
    {
      stop_uart_bridge_backend(false);
    }
    i2cHelperBridgeRunning = true;
    i2cHelperBridgeStatusShown = false;
    APP_LOGI("i2c", "bridge started, logs suspended\r\n");
    app_log_suspend();
  }

  if (spiHelperBridgeRunning && spi_bridge_flag == 0 && !ble_uses_spi_backend())
  {
    stop_spi_backend(false);
  }

  if (desiredMode != i2cActiveMode)
  {
    discard_usb_serial_input();
    discard_serial_input();
    ble_clear_rx_queue();
  }
  ensure_i2c_mode(desiredMode);

  if (!i2cHelperBridgeStatusShown)
  {
    if (desiredMode == I2cTransportMode::Bridge && i2c_extarea != NULL && lv_obj_is_valid(i2c_extarea))
    {
      lv_textarea_set_text(i2c_extarea, "");
    }
    i2cHelperBridgeStatusShown = true;
  }

  if (i2cscan_flag != 1)
  {
    return;
  }

  if (desiredMode == I2cTransportMode::Listen)
  {
    i2cHelperOutputTextArea = i2c_extarea;
    while (uartHelperUsbStarted && USBSerial.available() > 0)
    {
      char c = (char)USBSerial.read();
      if (c == '\r')
      {
        continue;
      }
      if (c == '\n')
      {
        String command = i2cHelperCommandBuffer;
        i2cHelperCommandBuffer = "";
        command.trim();
        if (command.length() > 0)
        {
          i2c_helper_append_text("RX <- ", "ERR listen mode");
          upper_transport_send_line(UpperTransport::Usb, "ERR listen mode");
        }
        continue;
      }
      if (i2cHelperCommandBuffer.length() < 240)
      {
        i2cHelperCommandBuffer += c;
      }
    }
    drain_i2c_listener_events(UpperTransport::Usb, i2c_extarea);
  }
  else
  {
    while (uartHelperUsbStarted && USBSerial.available() > 0)
    {
      uint8_t c = (uint8_t)USBSerial.read();
      i2c_bridge_process_bytes(&c, 1, UpperTransport::Usb, i2c_extarea);
    }
    i2c_bridge_flush_idle(UpperTransport::Usb, i2c_extarea);
  }
#else
  if (i2cscan_flag == 1)
  {

    Wire1.begin(6, 7);
    lv_textarea_add_text(i2c_extarea, "Scanning...\n");
    APP_LOGI("i2c", "scan started\r\n");

    nDevices = 0;
    for (address = 1; address < 127; address++)
    {
      Wire1.beginTransmission(address); // 从指定的地址开始向I2C从设备进行传输
      error = Wire1.endTransmission();  // 停止与从机的数据传输
      if (error == 0)
      {
        char i2c_address[20];
        lv_textarea_add_text(i2c_extarea, "I2C device address 0x");
        if (address < 16)
          lv_textarea_add_text(i2c_extarea, "0");
        sprintf(i2c_address, "%X\n", address);
        lv_textarea_add_text(i2c_extarea, i2c_address);

        nDevices++;
      }
      else if (error == 4)
      {
        char i2c_address[20];
        lv_textarea_add_text(i2c_extarea, "Unknown error at address 0x");
        if (address < 16)
          lv_textarea_add_text(i2c_extarea, "0");
        sprintf(i2c_address, "%X\n", address);
        lv_textarea_add_text(i2c_extarea, i2c_address);
      }
    }
    if (nDevices == 0)
    {
      lv_textarea_add_text(i2c_extarea, "No I2C devices found");
      APP_LOGW("i2c", "scan: no devices found\r\n");
    }
    else
    {
      lv_textarea_add_text(i2c_extarea, "done\n");
      APP_LOGI("i2c", "scan done, devices=%d\r\n", nDevices);
    }

    i2cscan_flag = 0;
  }
#endif
}

void spi_bridge_task()
{
#if ARDUINO_USB_MODE && !ARDUINO_USB_CDC_ON_BOOT
  if (spi_bridge_flag != 1 && !ble_uses_spi_backend())
  {
    if (spiHelperBridgeRunning)
    {
      discard_usb_serial_input();
      discard_serial_input();
      ble_clear_rx_queue();
      stop_spi_backend(BluetoothSerial_flag == 0);
      APP_LOGI("spi", "bridge stopped\r\n");
    }
    return;
  }

  begin_usb_logging_if_needed();
  if (!spiHelperBridgeRunning)
  {
    discard_usb_serial_input();
    discard_serial_input();
    ble_clear_rx_queue();
    if (uartHelperBridgeRunning && uart_helper_flag == 0)
    {
      stop_uart_bridge_backend(false);
    }
    if (i2cActiveMode != I2cTransportMode::None && i2cscan_flag == 0 && !ble_uses_i2c_backend())
    {
      stop_i2c_backend();
    }
    spiHelperBridgeRunning = true;
    spiHelperBridgeStatusShown = false;
    APP_LOGI("spi", "bridge started, logs suspended\r\n");
    app_log_suspend();
    spi_bridge_begin_hardware();
  }

  if (!spiHelperBridgeStatusShown)
  {
    if (spi_extarea != NULL && lv_obj_is_valid(spi_extarea))
    {
      lv_textarea_set_text(spi_extarea, "");
    }
    spiHelperBridgeStatusShown = true;
  }

  if (spi_bridge_flag == 1)
  {
    while (uartHelperUsbStarted && USBSerial.available() > 0)
    {
      uint8_t c = (uint8_t)USBSerial.read();
      spi_bridge_process_bytes(&c, 1, UpperTransport::Usb, spi_extarea);
    }
    spi_bridge_flush_idle(UpperTransport::Usb, spi_extarea);
  }
#endif
}

void uart_helper_task() // 串口助手任务
{
#if ARDUINO_USB_MODE && !ARDUINO_USB_CDC_ON_BOOT
  if (uart_helper_flag != 1)
  {
    if (uartHelperBridgeRunning)
    {
      uart_helper_stop_bridge();
    }
    return;
  }

  char buf[16];
  lv_dropdown_get_selected_str(uart_list, buf, sizeof(buf));
  long newBaudRate = atol(buf);
  if (newBaudRate <= 0)
  {
    newBaudRate = currentBaudRate > 0 ? currentBaudRate : 115200;
  }

  uart_helper_start_bridge(newBaudRate);
  uart_helper_pump_bridge();
#else
  if (uart_helper_flag == 1)
  {

    char buf[10];
    lv_dropdown_get_selected_str(uart_list, buf, sizeof(buf));
    long newBaudRate = 0;

    if (strcmp(buf, "1200") == 0)
    {
      newBaudRate = 1200;
    }
    else if (strcmp(buf, "2400") == 0)
    {
      newBaudRate = 2400;
    }
    else if (strcmp(buf, "4800") == 0)
    {
      newBaudRate = 4800;
    }
    else if (strcmp(buf, "9600") == 0)
    {
      newBaudRate = 9600;
    }
    else if (strcmp(buf, "19200") == 0)
    {
      newBaudRate = 19200;
    }
    else if (strcmp(buf, "43000") == 0)
    {
      newBaudRate = 43000;
    }
    else if (strcmp(buf, "76800") == 0)
    {
      newBaudRate = 76800;
    }
    else if (strcmp(buf, "115200") == 0)
    {
      newBaudRate = 115200;
    }
    else if (strcmp(buf, "128000") == 0)
    {
      newBaudRate = 128000;
    }
    else if (strcmp(buf, "230400") == 0)
    {
      newBaudRate = 230400;
    }
    else if (strcmp(buf, "256000") == 0)
    {
      newBaudRate = 256000;
    }
    else if (strcmp(buf, "460800") == 0)
    {
      newBaudRate = 460800;
    }
    else if (strcmp(buf, "921600") == 0)
    {
      newBaudRate = 921600;
    }
    if (newBaudRate != currentBaudRate)
    {
      Serial.end();                  // 结束当前串口
      Serial.begin(newBaudRate);     // 以新波特率开始串口
      currentBaudRate = newBaudRate; // 更新当前波特率
      save_persistent_settings();
    }
    if (Serial.available() > 0)
    {
      String input = Serial.readStringUntil('\n');
      lv_textarea_add_text(uart_extarea, input.c_str());
    }
  }
#endif
}

void DSO_task() // 简易示波器任务
{

  if (DSO_flag == 1)
  {
    for (int i = 0; i < SAMPLE_COUNT; i++)
    {
      adcValues[i] = analogRead(4); // Read ADC values
      lv_chart_set_next_value(DSO_chart, DSO_ser, adcValues[i]);
    }

    float maxValue;
    float minValue = 4095;
    float peakToPeakValue;

    for (int i = 0; i < SAMPLE_COUNT; i++)
    {
      if (adcValues[i] > maxValue)
      {
        maxValue = adcValues[i];
      }
      if (adcValues[i] < minValue)
      {
        minValue = adcValues[i];
      }
    }
    maxValue = maxValue / 4095 * 3.3;
    minValue = minValue / 4095 * 3.3;

    peakToPeakValue = maxValue - minValue; // 计算峰峰值

    sprintf(maxValueStr, "%0.2f", maxValue);
    sprintf(minValueStr, "%0.2f", minValue);
    sprintf(peakToPeakValueStr, "%0.2f", peakToPeakValue);
  }
}

void keypad_read(lv_indev_drv_t *indev_drv, lv_indev_data_t *data) // 按键扫描函数（可识别长按短按）
{
  static uint32_t last_key = 0;
  static uint32_t push_start_time = 0; // 记录按下的时间
  static bool push_pressed = false;    // 记录PUSH_PIN是否按下
  uint8_t key_state = 0;
  uint32_t act_key;

  // 读取按键状态
  if (digitalRead(RIGHT_PIN) == LOW)
  {
    key_state = 1; // 按键 1
  }
  else if (digitalRead(LEFT_PIN) == LOW)
  {
    key_state = 2; // 按键 2
  }
  else if (digitalRead(PUSH_PIN) == LOW)
  {
    if (!push_pressed)
    {
      push_pressed = true;        // 标记PUSH_PIN按下
      push_start_time = millis(); // 记录按下时间
    }
    key_state = 3; // 按键 3
  }
  else
  {
    key_state = 0;        // 没有按键按下
    push_pressed = false; // 重置PUSH_PIN状态
  }

  if (key_state != 0)
  {
    data->state = LV_INDEV_STATE_PR;

    switch (key_state)
    {
    case 1:
      act_key = LV_KEY_NEXT; // 短按 RIGHT_PIN
      last_key = act_key;
      break;
    case 2:
      act_key = LV_KEY_PREV; // 短按 LEFT_PIN
      last_key = act_key;
      break;
    case 3: // 检测PUSH_PIN的长按和短按
      if (push_pressed)
      {
        if (millis() - push_start_time >= LONG_PRESS_THRESHOLD)
        {
          lv_event_send(lv_scr_act(), LV_EVENT_LONG_PRESSED, NULL);
          last_key = act_key;
        }
        if (push_pressed && (millis() - push_start_time < LONG_PRESS_THRESHOLD))
        {
          act_key = LV_KEY_ENTER; // 短按处理
          last_key = act_key;
        }
      }
      break;
    default:
      break;
    }
    buzzer_task(); // 按下后触发蜂鸣器
  }
  else
  {
    data->state = LV_INDEV_STATE_REL;
  }

  data->key = last_key; // 更新状态
}

void ina266_task() // 功率监测任务
{

  if (ina266_flag == 1)
  {
    vol = INA.getBusMilliVolts(deviceNumber);
    cur = INA.getBusMicroAmps(deviceNumber) / 5000;
    wat = INA.getBusMicroWatts(deviceNumber);

    if (cur > 20 * 1000)
    {
      cur = 0;
    }

    v = vol / 1000.0;
    a = cur / 1000.0;
    w = v * a;

    if (v > 10)
    {
      sprintf(voltageStr, "%0.2f", v);
    }
    else
    {
      sprintf(voltageStr, "%0.3f", v);
    }

    if (a > 10)
    {
      sprintf(currentStr, "%0.2f", a);
    }
    else
    {
      sprintf(currentStr, "%0.3f", a);
    }

    if (w > 10)
    {
      sprintf(powerStr, "%0.2f", w);
    }
    else
    {
      sprintf(powerStr, "%0.3f", w);
    }

    mAH += cur;
    sprintf(mAHStr, "%0.3f", mAH / (60 * 60) / 1000.0);
  }
}

void BluetoothSerial_task() // 无线串口任务（基于BLE实现）
{
  static BleProtocolMode lastBleMode = BleProtocolMode::Uart;
  static bool bleModeInitialized = false;

  if (BluetoothSerial_flag == 0)
  {
    ble_clear_rx_queue();
    i2c_helper_reset_command_mode();
    spi_helper_reset_command_mode();
    discard_serial_input();
    discard_usb_serial_input();
    stop_ble_bridge_backend();
    bleModeInitialized = false;
    return;
  }

  if (BluetoothSerial_flag == 1)
  {
    ble_clear_rx_queue();
    i2c_helper_reset_command_mode();
    spi_helper_reset_command_mode();
    discard_serial_input();
    if (ble_usb_passthrough_enabled)
    {
      begin_usb_logging_if_needed();
      discard_usb_serial_input();
      bleUsbPassthroughActive = true;
    }
    else
    {
      bleUsbPassthroughActive = false;
    }
    bleBridgeRunning = true;
    APP_LOGI("ble", "bridge started, logs suspended\r\n");
    app_log_suspend();
    BLEDevice::init("Exlink"); // 创建一个BLE设备

    pServer = BLEDevice::createServer();            // 创建一个BLE服务
    pServer->setCallbacks(new MyServerCallbacks()); // 设置回调

    BLEService *pService = pServer->createService(SERVICE_UUID); // 创建蓝牙服务器

    // 创建发送特征，添加描述符，设置通知权限
    pTxCharacteristic = pService->createCharacteristic(CHARACTERISTIC_UUID_TX, BLECharacteristic::PROPERTY_NOTIFY);
    pTxCharacteristic->addDescriptor(new BLE2902());
    // 创建接收特征，设置回调函数，设置可写权限
    pRxCharacteristic = pService->createCharacteristic(CHARACTERISTIC_UUID_RX, BLECharacteristic::PROPERTY_WRITE);
    pRxCharacteristic->setCallbacks(new MyCallbacks());
    BluetoothSerial_flag = 2;
    pService->start();                  // 启动服务
    pServer->getAdvertising()->start(); // 开始广播
    APP_LOGI("ble", "advertising started\r\n");
    BluetoothSerial_flag = 2;
  }
  if (BluetoothSerial_flag == 2)
  {
    long selectedBaud = currentBaudRate;
    BleProtocolMode mode = get_ble_protocol_mode(&selectedBaud);
    long newBaudRate = selectedBaud;
    long previousBaudRate = currentBaudRate;
    if (!bleModeInitialized || mode != lastBleMode)
    {
      ble_clear_rx_queue();
      i2c_helper_reset_command_mode();
      spi_helper_reset_command_mode();
      discard_serial_input();
      if (bleUsbPassthroughActive)
      {
        discard_usb_serial_input();
      }
      if (uartHelperBridgeRunning && uart_helper_flag == 0)
      {
        stop_uart_bridge_backend(false);
      }
      bleModeInitialized = true;
      lastBleMode = mode;
    }
    currentBaudRate = selectedBaud;
    if (bleUsbPassthroughActive && !deviceConnected)
    {
      if (mode == BleProtocolMode::Uart && newBaudRate != previousBaudRate)
      {
        currentBaudRate = newBaudRate;
        save_persistent_settings();
      }

      uint8_t usbBuffer[64];
      while (uartHelperUsbStarted && USBSerial.available() > 0)
      {
        size_t usbChunk = (size_t)USBSerial.available();
        if (usbChunk > sizeof(usbBuffer))
        {
          usbChunk = sizeof(usbBuffer);
        }

        usbChunk = USBSerial.read(usbBuffer, usbChunk);
        if (usbChunk == 0)
        {
          break;
        }

        append_directional_bytes_to_ui(wireless_uart_extarea, "USB -> ", usbBuffer, usbChunk);
        apply_ble_transport_bytes(usbBuffer, usbChunk, mode, wireless_uart_extarea, UpperTransport::Usb);
      }

      if (mode == BleProtocolMode::I2cBridge)
      {
        i2cHelperBridgeRunning = true;
        ensure_i2c_mode(I2cTransportMode::Bridge);
        i2c_bridge_flush_idle(UpperTransport::Usb, wireless_uart_extarea);
      }
      else if (mode == BleProtocolMode::I2cListen)
      {
        i2cHelperBridgeRunning = true;
        ensure_i2c_mode(I2cTransportMode::Listen);
        drain_i2c_listener_events(UpperTransport::Usb, wireless_uart_extarea);
      }
      else if (i2cscan_flag != 1)
      {
        stop_i2c_backend();
        i2cHelperBridgeRunning = false;
      }

      if (mode == BleProtocolMode::Spi)
      {
        if (!spiHelperBridgeRunning)
        {
          spiHelperBridgeRunning = true;
          spi_bridge_begin_hardware();
        }
        spi_bridge_flush_idle(UpperTransport::Usb, wireless_uart_extarea);
      }
      else if (spi_bridge_flag != 1 && spiHelperBridgeRunning)
      {
        spi_helper_reset_command_mode();
        spiHelperBridgeRunning = false;
        spi_bridge_end_hardware();
      }

      if (mode == BleProtocolMode::Uart && Serial.available() > 0 && uartHelperUsbStarted)
      {
        uint8_t buffer[64];
        size_t chunk = (size_t)Serial.available();
        if (chunk > sizeof(buffer))
        {
          chunk = sizeof(buffer);
        }

        chunk = Serial.read(buffer, chunk);
        if (chunk > 0)
        {
          append_directional_bytes_to_ui(wireless_uart_extarea, "RX <- ", buffer, chunk);
          USBSerial.write(buffer, chunk);
        }
      }
    }
    if (mode == BleProtocolMode::Uart && newBaudRate != previousBaudRate)
    {
      Serial.end();                  // 结束当前串口
      Serial.begin(newBaudRate);     // 以新波特率开始串口
      currentBaudRate = newBaudRate; // 更新当前波特率
      save_persistent_settings();
    }

    if (deviceConnected) // 连接时执行串口转发
    {
      uint8_t bleBuffer[64];
      size_t bleChunk = ble_dequeue_rx_bytes(bleBuffer, sizeof(bleBuffer));
      if (bleChunk > 0)
      {
        append_directional_bytes_to_ui(wireless_uart_extarea, "TX -> ", bleBuffer, bleChunk);
        apply_ble_transport_bytes(bleBuffer, bleChunk, mode, wireless_uart_extarea, UpperTransport::Ble);
      }

      if (bleUsbPassthroughActive)
      {
        uint8_t usbBuffer[64];
        while (uartHelperUsbStarted && USBSerial.available() > 0)
        {
          size_t usbChunk = (size_t)USBSerial.available();
          if (usbChunk > sizeof(usbBuffer))
          {
            usbChunk = sizeof(usbBuffer);
          }

          usbChunk = USBSerial.read(usbBuffer, usbChunk);
          if (usbChunk == 0)
          {
            break;
          }

          append_directional_bytes_to_ui(wireless_uart_extarea, "USB -> ", usbBuffer, usbChunk);
          apply_ble_transport_bytes(usbBuffer, usbChunk, mode, wireless_uart_extarea, UpperTransport::Usb);
        }
      }

      if (mode == BleProtocolMode::Uart && newBaudRate != previousBaudRate)
      {
        currentBaudRate = newBaudRate;
        save_persistent_settings();
      }

      if (mode == BleProtocolMode::I2cBridge)
      {
        i2cHelperBridgeRunning = true;
        ensure_i2c_mode(I2cTransportMode::Bridge);
        i2c_bridge_flush_idle(UpperTransport::Ble, wireless_uart_extarea);
        if (bleUsbPassthroughActive)
        {
          i2c_bridge_flush_idle(UpperTransport::Usb, wireless_uart_extarea);
        }
      }
      else if (mode == BleProtocolMode::I2cListen)
      {
        i2cHelperBridgeRunning = true;
        ensure_i2c_mode(I2cTransportMode::Listen);
        drain_i2c_listener_events(UpperTransport::Ble, wireless_uart_extarea);
        if (bleUsbPassthroughActive)
        {
          drain_i2c_listener_events(UpperTransport::Usb, wireless_uart_extarea);
        }
      }
      else if (i2cscan_flag != 1)
      {
        stop_i2c_backend();
        i2cHelperBridgeRunning = false;
      }

      if (mode == BleProtocolMode::Spi)
      {
        if (!spiHelperBridgeRunning)
        {
          spiHelperBridgeRunning = true;
          spi_bridge_begin_hardware();
        }
        spi_bridge_flush_idle(UpperTransport::Ble, wireless_uart_extarea);
        if (bleUsbPassthroughActive)
        {
          spi_bridge_flush_idle(UpperTransport::Usb, wireless_uart_extarea);
        }
      }
      else if (spi_bridge_flag != 1 && spiHelperBridgeRunning)
      {
        spi_helper_reset_command_mode();
        spiHelperBridgeRunning = false;
        spi_bridge_end_hardware();
      }

      if (mode == BleProtocolMode::Uart && Serial.available() > 0)
      {
        uint8_t buffer[64];
        size_t chunk = (size_t)Serial.available();
        if (chunk > sizeof(buffer))
        {
          chunk = sizeof(buffer);
        }

        chunk = Serial.read(buffer, chunk);
        if (chunk > 0)
        {
          append_directional_bytes_to_ui(wireless_uart_extarea, "RX <- ", buffer, chunk);

          ble_notify_bytes(buffer, chunk);
          if (bleUsbPassthroughActive && uartHelperUsbStarted)
          {
            USBSerial.write(buffer, chunk);
          }
        }
      }
    }

    if (!deviceConnected && oldDeviceConnected) // 未连接时执行蓝牙广播
    {
      delay(500);
      pServer->startAdvertising();
      APP_LOGI("ble", "advertising restarted\r\n");
      oldDeviceConnected = deviceConnected;
    }
    if (deviceConnected && !oldDeviceConnected) // 更新蓝牙状态
    {
      oldDeviceConnected = deviceConnected;
    }
  }
}

void FREcount_task() // 数字频率计任务
{
  if (FREcount_flag == 1)
  {
    pcnt_config_t pcnt_config = {
        .pulse_gpio_num = 5,                // 输入引脚
        .ctrl_gpio_num = PCNT_PIN_NOT_USED, // 不使用控制引脚
        .lctrl_mode = PCNT_MODE_KEEP,       // 脉冲计数模式
        .hctrl_mode = PCNT_MODE_KEEP,       // 禁用高电平计数
        .pos_mode = PCNT_COUNT_INC,         // 正脉冲计数
        .neg_mode = PCNT_COUNT_DIS,         // 禁用负脉冲计数
        .unit = PCNT_UNIT,                  // 使用的PCNT单元
        .channel = PCNT_CHANNEL_0,
    };
    pcnt_unit_config(&pcnt_config); // 配置PCNT单元
    pcnt_counter_clear(PCNT_UNIT);  // 启动计数
    FREcount_flag = 2;
  }
  if (FREcount_flag == 2)
  {
    unsigned long currentMillis = millis();
    pcnt_get_counter_value(PCNT_UNIT, &count);
    unsigned long currentinterval = currentMillis - previousMillis;
    if (currentinterval >= interval) // 如果达到读取间隔
    {

      //  计算频率（假设每次读取的时间为1秒）
      //  unsigned long frequency = count/currentinterval*1000; // 频率 = 计数值（赫兹）
      sprintf(freqencyStr, "%d", count * 8); // 清零计数
      pcnt_counter_clear(PCNT_UNIT);         // 更新数据
      previousMillis = currentMillis;        // 更新上次读取计数的时间
    }
  }
}

// 屏幕打点函数
void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p)
{

  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);

  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, w, h);
  tft.pushColors((uint16_t *)&color_p->full, w * h, true);
  tft.endWrite();

  lv_disp_flush_ready(disp);
}

// 触摸屏回调函数
void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data)
{
  TouchInfos tp;
  tp = cst816t.GetTouchInfo();
  bool touched = tp.touching;
  if (!touched)
  {
    data->state = LV_INDEV_STATE_REL;
  }
  if (touched)
  {
    data->state = LV_INDEV_STATE_PR;
    data->point.x = tp.y;
    data->point.y = TFT_WIDTH - tp.x;
  }
}

// 定时器中断服务函数
void tim1Interrupt()
{
  lv_tick_inc(1);
}

// lvgl任务处理函数
void lvgl_handler(void *pvParameters)
{
  while (1)
  {
    lv_timer_handler(); /* let the GUI do its work */
    delay(5);
  }
}

extern "C" void save_persistent_settings(void)
{
  prefs.begin("usolve", false);
  prefs.putInt("p11v", constrain(power_preset_11v, 1, 126));
  prefs.putInt("p5v", constrain(power_preset_5v, 1, 126));
  prefs.putInt("p3v3", constrain(power_preset_3v3, 1, 126));
  prefs.putInt("pboot", constrain(power_boot_preset, 1, 126));
  prefs.putInt("pwmf", max(pwm_Freq, 0));
  prefs.putInt("pwmd", constrain(pwm_Duty, 0, 100));
  prefs.putInt("servo", constrain(servo_angle, 0, 180));
  prefs.putFloat("buzz", constrain(buzzer_volume_percent, 0.0f, 100.0f));
  prefs.putLong("baud", currentBaudRate);
  prefs.putBool("logen", log_config_enabled);
  prefs.putInt("logch", (int)log_config_channel);
  prefs.putInt("loglv", (int)log_config_level);
  prefs.putBool("bleusb", ble_usb_passthrough_enabled);
  prefs.end();
}

extern "C" void load_persistent_settings(void)
{
  prefs.begin("usolve", true);
  power_preset_11v = constrain(prefs.getInt("p11v", power_preset_11v), 1, 126);
  power_preset_5v = constrain(prefs.getInt("p5v", power_preset_5v), 1, 126);
  power_preset_3v3 = constrain(prefs.getInt("p3v3", power_preset_3v3), 1, 126);
  power_boot_preset = constrain(prefs.getInt("pboot", power_boot_preset), 1, 126);
  pwm_Freq = max(prefs.getInt("pwmf", pwm_Freq), 0);
  pwm_Duty = constrain(prefs.getInt("pwmd", pwm_Duty), 0, 100);
  servo_angle = constrain(prefs.getInt("servo", servo_angle), 0, 180);
  buzzer_volume_percent = constrain(prefs.getFloat("buzz", buzzer_volume_percent), 0.0f, 100.0f);
  currentBaudRate = prefs.getLong("baud", currentBaudRate);
  log_config_enabled = prefs.getBool("logen", log_config_enabled);
  log_config_channel = sanitize_log_channel(prefs.getInt("logch", (int)log_config_channel));
  log_config_level = sanitize_log_level(prefs.getInt("loglv", (int)log_config_level));
  ble_usb_passthrough_enabled = prefs.getBool("bleusb", ble_usb_passthrough_enabled);
  prefs.end();

  apply_configured_log_state();
}

void servo_task()
{
  if (servo_flag == 1)
  {
    pwm_flag = 0;

    if (!servo_ledc_ready)
    {
      if (configure_pwm_channel(3, 50, servo_resolution_bits))
      {
        ledcAttachPin(5, 3);
        servo_ledc_ready = true;
        new_servo_angle = -1;
      }
      else
      {
        return;
      }
    }

    int clamped_angle = constrain(servo_angle, 0, 180);
    if (clamped_angle != new_servo_angle)
    {
      const uint32_t max_duty = (1U << servo_resolution_bits) - 1U;
      const float pulse_us = 500.0f + (2000.0f * clamped_angle / 180.0f);
      const uint32_t duty_value = (uint32_t)((pulse_us / 20000.0f) * max_duty + 0.5f);
      ledcWrite(3, duty_value);
      new_servo_angle = clamped_angle;
    }
  }
  else
  {
    new_servo_angle = -1;
    if (servo_ledc_ready)
    {
      ledcWrite(3, 0);
    }
  }
}

void servo_encoder_task()
{
  static uint8_t last_right_state = HIGH;
  static uint8_t last_left_state = HIGH;
  static unsigned long right_repeat_at = 0;
  static unsigned long left_repeat_at = 0;
  static unsigned long right_hold_started = 0;
  static unsigned long left_hold_started = 0;

  auto get_repeat_interval_ms = [](unsigned long held_ms) -> unsigned long
  {
    if (held_ms >= SERVO_REPEAT_ACCEL_WINDOW_MS)
    {
      return SERVO_REPEAT_MIN_INTERVAL_MS;
    }

    const unsigned long base_interval = SERVO_REPEAT_INTERVAL_MS;
    const unsigned long min_interval = SERVO_REPEAT_MIN_INTERVAL_MS;
    const unsigned long interval_delta = base_interval - min_interval;
    return base_interval - ((interval_delta * held_ms) / SERVO_REPEAT_ACCEL_WINDOW_MS);
  };

  uint8_t right_state = digitalRead(RIGHT_PIN);
  uint8_t left_state = digitalRead(LEFT_PIN);

  if (servo_flag == 1)
  {
    bool changed = false;
    unsigned long now = millis();
    int delta = 0;

    if (last_right_state == HIGH && right_state == LOW)
    {
      delta -= 1;
      right_hold_started = now;
      right_repeat_at = now + SERVO_REPEAT_INITIAL_DELAY_MS;
    }
    else if (right_state == LOW && right_repeat_at != 0 && now >= right_repeat_at)
    {
      delta -= 1;
      right_repeat_at = now + get_repeat_interval_ms(now - right_hold_started);
    }
    else if (right_state == HIGH)
    {
      right_repeat_at = 0;
      right_hold_started = 0;
    }

    if (last_left_state == HIGH && left_state == LOW)
    {
      delta += 1;
      left_hold_started = now;
      left_repeat_at = now + SERVO_REPEAT_INITIAL_DELAY_MS;
    }
    else if (left_state == LOW && left_repeat_at != 0 && now >= left_repeat_at)
    {
      delta += 1;
      left_repeat_at = now + get_repeat_interval_ms(now - left_hold_started);
    }
    else if (left_state == HIGH)
    {
      left_repeat_at = 0;
      left_hold_started = 0;
    }

    if (delta != 0)
    {
      servo_angle = constrain(servo_angle + delta, 0, 180);
      changed = true;
    }

    if (changed)
    {
      if (servo_slider)
      {
        lv_slider_set_value(servo_slider, servo_angle, LV_ANIM_OFF);
      }

      if (servo_angle_text)
      {
        char angle_str[8];
        snprintf(angle_str, sizeof(angle_str), "%d", servo_angle);
        lv_textarea_set_text(servo_angle_text, angle_str);
      }

      buzzer_task();
    }
  }
  else
  {
    right_repeat_at = 0;
    left_repeat_at = 0;
    right_hold_started = 0;
    left_hold_started = 0;
  }

  last_right_state = right_state;
  last_left_state = left_state;
}

void setup()
{
  esp_task_wdt_delete(NULL);  // 删除当前任务的看门狗
  install_log_filter_once();
  load_persistent_settings();
  Serial.begin(currentBaudRate);
  route_debug_output_to_uart0();
  APP_LOGI("boot", "uart0 debug active\r\n");
  APP_LOGI("boot", "ui mode = full\r\n");
  pinMode(1, OUTPUT);
  digitalWrite(1, LOW);
  pinMode(3, OUTPUT);
  if (ledcSetup(1, 1000, 8) > 0)
  {
    ledcAttachPin(3, 1);
    ledcWrite(1, 0);
    buzzer_ledc_ready = true;
  }
  pinMode(RIGHT_PIN, INPUT_PULLUP);
  pinMode(LEFT_PIN, INPUT_PULLUP);
  pinMode(PUSH_PIN, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetPinAttenuation(2, ADC_11db);
  analogSetPinAttenuation(4, ADC_11db);
  tft.init();
  tft.setRotation(3); // 设置显示方向
  // cst816t.begin();    // 初始化触摸屏

  lv_init();
  if (!allocate_lvgl_draw_buffer())
  {
    delay(250);
    ESP.restart();
  }
  lv_disp_draw_buf_init(&draw_buf, draw_buf_pixels, NULL, draw_buf_pixel_count);
  static lv_disp_drv_t disp_drv; // 初始化显示器

  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = tft.width();
  disp_drv.ver_res = tft.height();
  disp_drv.flush_cb = my_disp_flush;
  disp_drv.draw_buf = &draw_buf;
  disp_drv.sw_rotate = 0;             // 屏幕镜像
  disp_drv.rotated = LV_DISP_ROT_NONE; // 屏幕旋转
  lv_disp_drv_register(&disp_drv);    // 注册显示屏

  static lv_indev_drv_t indev_drv1;
  lv_indev_drv_init(&indev_drv1);
  indev_drv1.type = LV_INDEV_TYPE_POINTER; // 设置为触摸屏类型
  indev_drv1.read_cb = my_touchpad_read;   // 注册回调函数
  lv_indev_drv_register(&indev_drv1);      // 注册输入设备

  static lv_indev_drv_t indev_drv2;
  lv_indev_drv_init(&indev_drv2);
  indev_drv2.read_cb = keypad_read;                  // 注册回调函数
  indev_drv2.type = LV_INDEV_TYPE_KEYPAD;            // 设置为按键类型
  indev_keypad = lv_indev_drv_register(&indev_drv2); // 注册输入设备

  // 启动定时器为lvgl提供心跳时钟
  tim1 = timerBegin(0, 80, true);
  timerAttachInterrupt(tim1, tim1Interrupt, true);
  timerAlarmWrite(tim1, 1000, true);
  timerAlarmEnable(tim1);

  ledcWrite(1, 3);
  Wire.begin(INTERNAL_I2C_SDA, INTERNAL_I2C_SCL);
  Wire1.begin(EXTERNAL_I2C_SDA, EXTERNAL_I2C_SCL);
  uint8_t devicesFound = 0;
  while (deviceNumber == UINT8_MAX)
  {
    devicesFound = INA.begin(10, 10000);
    if (devicesFound > 0)
    {
      APP_LOGI("ina", "%s\r\n", INA.getDeviceName(devicesFound - 1));
    }
    for (uint8_t i = 0; i < devicesFound; i++)
    {

      if (strcmp(INA.getDeviceName(i), "INA226") == 0)
      {
        deviceNumber = i;
        INA.reset(deviceNumber);

        break;
      }
    }
    if (deviceNumber == UINT8_MAX)
    {
      APP_LOGW("ina", "No INA found. Waiting 5s and retrying...\r\n");
      delay(5000);
    }
  }
  APP_LOGI("ina", "Found INA at device number %u\r\n\r\n", (unsigned)deviceNumber);
  INA.setAveraging(4, deviceNumber);
  INA.setBusConversion(8244, deviceNumber);            // 最大转换时间8.244ms
  INA.setShuntConversion(8244, deviceNumber);          // 最大转换时间8.244ms
  INA.setMode(INA_MODE_CONTINUOUS_BOTH, deviceNumber); // 连续转换模式

  APP_LOGI("ui", "ui_init start\r\n");
  ui_init(); // 初始化ui界面
  APP_LOGI("ui", "ui_init done\r\n");
  APP_LOGI("boot", "Setup done\r\n");
  mcp4017_init();
  route_debug_output_to_usb();
  ledcWrite(1, 0);
}

void loop()
{
  // lvgl任务处理函数
  lv_task_handler();
  buzzer_update_task();
  // 用户任务处理函数
  ina266_task();
  mcp4017_task();
  pwm_task();
  servo_task();
  servo_encoder_task();
  i2cscan_task();
  spi_bridge_task();
  uart_helper_task();
  DSO_task();
  BluetoothSerial_task();
  FREcount_task();
}
