#include <Arduino.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <AiEsp32RotaryEncoder.h>

/*
  Hardware Diagnostic Sketch for Rotary Encoder

  This sketch reads the digital state of the pins connected to your rotary encoder
  to help debug hardware issues. It bypasses all other libraries.

  Instructions:
  1. Upload this sketch to your ESP32.
  2. Open the Serial Monitor at 115200 baud.
  3. The initial state of the pins will be printed. They should all be HIGH because of the external pull-up resistors.
  4. Turn the encoder. You should see messages indicating that Pin A and Pin B are changing state (going LOW).
  5. Press the button. You should see a message that the Button pin is changing state.
     Based on the schematic, this will likely not work as expected.
*/

// Display and LVGL variables
TFT_eSPI tft = TFT_eSPI();
static lv_color_t buf[TFT_WIDTH * 10];
lv_display_t * disp;

// Encoder pins - replace with your actual pins
#define ROTARY_ENCODER_A_PIN 36 // SENSOR_VP
#define ROTARY_ENCODER_B_PIN 34 // IO34
#define ROTARY_ENCODER_BUTTON_PIN 39 // SENSOR_VN
#define ROTARY_ENCODER_VCC_PIN -1 /* 27 put -1 of Rotary encoder VCC is connected directly to 3,3V; else you can use declared output pin for powering rotary encoder */
#define ROTARY_ENCODER_STEPS 4

AiEsp32RotaryEncoder rotaryEncoder = AiEsp32RotaryEncoder(ROTARY_ENCODER_A_PIN, ROTARY_ENCODER_B_PIN, ROTARY_ENCODER_BUTTON_PIN, ROTARY_ENCODER_VCC_PIN, ROTARY_ENCODER_STEPS, false);
lv_indev_t * encoder_indev;

lv_obj_t * menu;
lv_obj_t * status_bar;
lv_group_t * g;

// Display flushing function
void my_disp_flush(lv_display_t * disp, const lv_area_t *area, uint8_t *color_p) {
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);
    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t *)color_p, w * h, true);
    tft.endWrite();
    lv_display_flush_ready(disp);
}

// Encoder reading function
void my_encoder_read(lv_indev_t * indev, lv_indev_data_t * data) {
    static int32_t last_encoder_val = 0;

    // Encoder rotation
    int32_t encoder_val = rotaryEncoder.readEncoder();
    int32_t diff = encoder_val - last_encoder_val;
    last_encoder_val = encoder_val;
    
    if(diff > 0) {
        data->key = LV_KEY_RIGHT;
    } else if (diff < 0) {
        data->key = LV_KEY_LEFT;
    }
    data->enc_diff = diff;

    // Encoder button
    if (rotaryEncoder.isEncoderButtonClicked()) {
        data->state = LV_INDEV_STATE_PRESSED;
        data->key = LV_KEY_ENTER;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}


void menu_event_handler(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if(code == LV_EVENT_CLICKED) {
        const char * txt = (const char *)lv_event_get_user_data(e);
        Serial.printf("Clicked: %s\n", txt);
    }
}

void create_status_bar(lv_obj_t * parent) {
    status_bar = lv_obj_create(parent);
    lv_obj_set_size(status_bar, 106, 240);
    lv_obj_align(status_bar, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_flex_flow(status_bar, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(status_bar, LV_FLEX_ALIGN_SPACE_AROUND, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* label_v = lv_label_create(status_bar);
    lv_label_set_text(label_v, "12.0 V");

    lv_obj_t* label_a = lv_label_create(status_bar);
    lv_label_set_text(label_a, "1.5 A");

    lv_obj_t* label_w = lv_label_create(status_bar);
    lv_label_set_text(label_w, "18.0 W");
}

void create_menu(lv_obj_t * parent) {
    menu = lv_menu_create(parent);
    lv_obj_set_size(menu, 214, 240);
    lv_obj_align(menu, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_t * menu_page = lv_menu_page_create(menu, NULL);

    lv_obj_t * section = lv_menu_section_create(menu_page);

    lv_obj_t * cont;
    lv_obj_t * label;

    const char* items[] = {"Settings", "Info", "Network", "Display", "Sound", "Reboot", NULL};
    for (int i = 0; items[i] != NULL; i++) {
        cont = lv_menu_cont_create(section);
        label = lv_label_create(cont);
        lv_label_set_text(label, items[i]);
        lv_obj_add_event_cb(cont, menu_event_handler, LV_EVENT_CLICKED, (void*)items[i]);
        lv_group_add_obj(g, cont);

        /*Style for focused state*/
        lv_obj_set_style_bg_color(cont, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_FOCUSED);
        lv_obj_set_style_text_color(cont, lv_color_white(), LV_STATE_FOCUSED);
    }

    lv_menu_set_page(menu, menu_page);
}

void setup() {
    Serial.begin(115200);

    // Initialize TFT and LVGL
    tft.begin();
    tft.setRotation(1); // Adjust for your display's orientation

    // Turn on the backlight
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH); // Or LOW, depending on the board's logic

    // Setup the encoder pin
    pinMode(ROTARY_ENCODER_A_PIN, INPUT);
    pinMode(ROTARY_ENCODER_B_PIN, INPUT);

    lv_init();

    disp = lv_display_create(320, 240);
    lv_display_set_flush_cb(disp, my_disp_flush);
    lv_display_set_buffers(disp, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);

    // Initialize and set a light theme
    lv_theme_t * theme = lv_theme_default_init(disp, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_RED), false, LV_FONT_DEFAULT);
    lv_disp_set_theme(disp, theme);

    // Initialize encoder
    rotaryEncoder.begin();
    rotaryEncoder.isButtonPulldown = true;
    rotaryEncoder.setup([] { rotaryEncoder.readEncoder_ISR(); }, [] { rotaryEncoder.readEncoder_ISR(); });
    rotaryEncoder.setBoundaries(0, 100, true); // Set circular to true for menu
    rotaryEncoder.setEncoderValue(0);

    // Initialize input device driver
    encoder_indev = lv_indev_create();
    lv_indev_set_type(encoder_indev, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(encoder_indev, my_encoder_read);

    // Add menu to a group for encoder navigation
    g = lv_group_create();
    lv_indev_set_group(encoder_indev, g);

    // Create UI
    create_status_bar(lv_screen_active());
    create_menu(lv_screen_active());

    lv_group_set_default(g);

    Serial.printf("setup done.\n");
}

void loop() {
    lv_tick_inc(5);
    lv_timer_handler(); // let LVGL do its work

    static lv_obj_t* last_focused = NULL;
    lv_obj_t* focused_obj = lv_group_get_focused(g);
    if (focused_obj != last_focused) {
        if (focused_obj) {
            Serial.printf("New focused object at: %p\n", focused_obj);
            if(lv_obj_get_group(focused_obj) == g) {
                Serial.println("Focused object is in our group 'g'.");
            } else {
                Serial.println("Focused object is NOT in our group 'g'.");
            }
        } else {
            Serial.println("Focus lost.");
        }
        last_focused = focused_obj;
    }
    
    delay(5);
}