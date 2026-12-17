/*
 * keypad.c
 *
 *  Created on: 17 Nov 2026
 *      Author: 892847
 */


#include "keypad.h"

/* ==============================
   KEYPAD ROW PINS - OUTPUT
   ============================== */

#define ROW1_PORT GPIOA
#define ROW1_PIN  GPIO_PIN_0

#define ROW2_PORT GPIOA
#define ROW2_PIN  GPIO_PIN_1

#define ROW3_PORT GPIOA
#define ROW3_PIN  GPIO_PIN_10

#define ROW4_PORT GPIOA
#define ROW4_PIN  GPIO_PIN_11


/* ==============================
   KEYPAD COLUMN PINS - INPUT
   ============================== */

#define COL1_PORT GPIOB
#define COL1_PIN  GPIO_PIN_0

#define COL2_PORT GPIOB
#define COL2_PIN  GPIO_PIN_1

#define COL3_PORT GPIOA
#define COL3_PIN  GPIO_PIN_8

#define COL4_PORT GPIOA
#define COL4_PIN  GPIO_PIN_9


/* Arrays containing row and column pins */

GPIO_TypeDef *row_ports[4] = {
    ROW1_PORT, ROW2_PORT, ROW3_PORT, ROW4_PORT
};

uint16_t row_pins[4] = {
    ROW1_PIN, ROW2_PIN, ROW3_PIN, ROW4_PIN
};

GPIO_TypeDef *col_ports[4] = {
    COL1_PORT, COL2_PORT, COL3_PORT, COL4_PORT
};

uint16_t col_pins[4] = {
    COL1_PIN, COL2_PIN, COL3_PIN, COL4_PIN
};


/* Keypad layout */

char keys[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};


/* ==============================
   INITIALISE KEYPAD
   ============================== */

void Keypad_Init(void)
{
    for (int i = 0; i < 4; i++)
    {
        HAL_GPIO_WritePin(
            row_ports[i],
            row_pins[i],
            GPIO_PIN_SET
        );
    }
}


/* ==============================
   READ KEYPAD
   ============================== */

char Keypad_GetKey(void)
{
    for (int row = 0; row < 4; row++)
    {
        /* Set all rows HIGH */

        for (int i = 0; i < 4; i++)
        {
            HAL_GPIO_WritePin(
                row_ports[i],
                row_pins[i],
                GPIO_PIN_SET
            );
        }

        /* Activate one row LOW */

        HAL_GPIO_WritePin(
            row_ports[row],
            row_pins[row],
            GPIO_PIN_RESET
        );

        HAL_Delay(1);

        /* Check all columns */

        for (int col = 0; col < 4; col++)
        {
            if (HAL_GPIO_ReadPin(
                    col_ports[col],
                    col_pins[col]) == GPIO_PIN_RESET)
            {
                HAL_Delay(20);

                /* Confirm key press */

                if (HAL_GPIO_ReadPin(
                        col_ports[col],
                        col_pins[col]) == GPIO_PIN_RESET)
                {
                    /* Wait until key is released */

                    while (HAL_GPIO_ReadPin(
                               col_ports[col],
                               col_pins[col]) == GPIO_PIN_RESET)
                    {
                        HAL_Delay(1);
                    }

                    /* Return all rows HIGH */

                    for (int i = 0; i < 4; i++)
                    {
                        HAL_GPIO_WritePin(
                            row_ports[i],
                            row_pins[i],
                            GPIO_PIN_SET
                        );
                    }

                    return keys[row][col];
                }
            }
        }
    }

    return '\0';
}


