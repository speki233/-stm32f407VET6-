#include "keys.h"

#include "stm32f4xx_hal.h"

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    bool active_high;
    bool raw;
    bool stable;
    uint32_t changed_at;
    uint32_t pressed_at;
    uint32_t repeated_at;
} key_state_t;

static key_state_t keys[4];

static bool key_is_pressed(const key_state_t *key)
{
    const bool level = HAL_GPIO_ReadPin(key->port, key->pin) == GPIO_PIN_SET;
    return key->active_high ? level : !level;
}

void keys_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOE, &gpio);

    gpio.Pin = GPIO_PIN_0;
    gpio.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOA, &gpio);

    keys[0] = (key_state_t){GPIOE, GPIO_PIN_4, false, false, false, 0, 0, 0};
    keys[1] = (key_state_t){GPIOE, GPIO_PIN_3, false, false, false, 0, 0, 0};
    keys[2] = (key_state_t){GPIOE, GPIO_PIN_2, false, false, false, 0, 0, 0};
    keys[3] = (key_state_t){GPIOA, GPIO_PIN_0, true, false, false, 0, 0, 0};

    const uint32_t now = HAL_GetTick();
    for (uint32_t i = 0; i < 4; ++i) {
        keys[i].raw = key_is_pressed(&keys[i]);
        keys[i].stable = keys[i].raw;
        keys[i].changed_at = now;
    }
}

key_event_t keys_poll(void)
{
    static const key_event_t events[4] = {
        KEY_EVENT_UP, KEY_EVENT_DOWN, KEY_EVENT_OK, KEY_EVENT_HOME};
    const uint32_t now = HAL_GetTick();

    for (uint32_t i = 0; i < 4; ++i) {
        key_state_t *key = &keys[i];
        const bool raw = key_is_pressed(key);
        if (raw != key->raw) {
            key->raw = raw;
            key->changed_at = now;
        }
        if ((now - key->changed_at) >= 18U && raw != key->stable) {
            key->stable = raw;
            if (raw) {
                key->pressed_at = now;
                key->repeated_at = now;
                return events[i];
            }
        }
    }

    for (uint32_t i = 0; i < 2; ++i) {
        key_state_t *key = &keys[i];
        if (key->stable && (now - key->pressed_at) >= 650U &&
            (now - key->repeated_at) >= 130U) {
            key->repeated_at = now;
            return events[i];
        }
    }

    return KEY_EVENT_NONE;
}
