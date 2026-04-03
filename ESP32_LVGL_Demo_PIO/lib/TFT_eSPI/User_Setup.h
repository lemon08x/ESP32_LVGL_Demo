// ==================================================
// TFT_eSPI User_Setup.h
// 复制到: Documents/Arduino/libraries/TFT_eSPI/User_Setup.h
// ==================================================

// ---- 驱动芯片 ----
#define ST7789_DRIVER
#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// ---- ST7789 SDA 读取 ----
#define TFT_SDA_READ

// ---- ESP32 引脚 (和参考项目一致) ----
#define TFT_MISO 19
#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS   14
#define TFT_DC   27
#define TFT_RST  33
#define TFT_BL   32

// ---- SPI 频率 ----
#define SPI_FREQUENCY       20000000
#define SPI_READ_FREQUENCY  10000000
#define SPI_TOUCH_FREQUENCY  2500000

// ---- 触摸屏 (XPT2046) ----
#define TOUCH_CS 12

// ---- 字体 ----
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_GFXFF
#define SMOOTH_FONT
