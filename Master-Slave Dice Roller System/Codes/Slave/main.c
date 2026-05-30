/*
 * ============================================================
 *  SLAVE MCU - ATmega32 @ 8MHz
 *  Dice Roller Game (Master-Slave USART Communication)
 * ============================================================
 *  Pin Assignments:
 *    PD0 (RXD)       : USART RX from Master TXD
 *    PC2             : LCD RS (Register Select)
 *    PC0             : LCD EN (Enable)
 *    PA0-PA7         : LCD D7-D0 (8-bit, REVERSED wiring, handled in code)
 *    LCD RW (pin 5)  : Connected directly to GND (write-only)
 *    LCD V0 (pin 3)  : Connected directly to GND (max contrast)
 * ============================================================
 *  Packet Format received: [0xFF][dice][player][status][0xFE]
 *  Status:
 *    0x00 = Normal roll, turn ends
 *    0x01 = Rolled a 6, roll again
 *    0x02 = Three 6s, eliminated
 *    0x03 = Turn reset, waiting for button
 * ============================================================
 *  LCD Display Format:
 *    Line 1: P1: 3 5 6 2      <- Roll history for current turn
 *    Line 2: Roll Again!      <- Current status message
 * ============================================================
 */

#define F_CPU 8000000UL

#include <avr/io.h>
#include <util/delay.h>

/* -------------------------------------------------------
 *  Packet Protocol (must match master.c)
 * ------------------------------------------------------- */
#define PACKET_START   0xFF
#define PACKET_END     0xFE
#define STATUS_NORMAL  0x00
#define STATUS_EXTRA   0x01
#define STATUS_ELIM    0x02
#define STATUS_RESET   0x03

/* -------------------------------------------------------
 *  LCD Pin Definitions
 *  Control: PORTC (PC2=RS, PC0=EN)
 *  Data bus: PORTA (PA0-PA7 = D0-D7, 8-bit mode)
 * ------------------------------------------------------- */
#define LCD_RS        PC2
#define LCD_EN        PC0
#define LCD_CTRL      PORTC
#define LCD_CTRL_DDR  DDRC
#define LCD_DATA      PORTA
#define LCD_DATA_DDR  DDRA

/* -------------------------------------------------------
 *  LCD Low-Level Functions
 * ------------------------------------------------------- */

/* -------------------------------------------------------
 *  Bit Reverse Helper
 *  CRITICAL FIX: Circuit wired PA0=D7 ... PA7=D0 (reversed)
 *  So every byte sent to LCD_DATA must be bit-reversed first.
 * ------------------------------------------------------- */
static unsigned char Reverse_Byte(unsigned char b)
{
    b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;  /* swap nibbles  */
    b = (b & 0xCC) >> 2 | (b & 0x33) << 2;  /* swap bit pairs */
    b = (b & 0xAA) >> 1 | (b & 0x55) << 1;  /* swap bits      */
    return b;
}

/* Pulse Enable pin with generous timing for Proteus reliability */
static void LCD_PulseEnable(void)
{
    LCD_CTRL &= ~(1 << LCD_EN);   /* Ensure EN starts LOW     */
    _delay_us(5);
    LCD_CTRL |=  (1 << LCD_EN);   /* EN HIGH                  */
    _delay_us(10);                 /* Hold HIGH for 10us       */
    LCD_CTRL &= ~(1 << LCD_EN);   /* EN LOW - data latched    */
    _delay_ms(2);                  /* Settle 2ms after pulse   */
}

/* Send a command byte to LCD */
void LCD_Command(unsigned char cmd)
{
    LCD_CTRL &= ~(1 << LCD_RS);   /* RS = 0: command mode     */
    LCD_CTRL &= ~(1 << LCD_EN);   /* EN LOW before data       */
    LCD_DATA = Reverse_Byte(cmd);  /* Reverse for wiring PA0=D7..PA7=D0 */
    _delay_us(5);                  /* Data setup time          */
    LCD_PulseEnable();
    _delay_ms(5);                  /* Command execution time   */
}

/* Send a data byte (character) to LCD */
void LCD_Data(unsigned char data)
{
    LCD_CTRL |=  (1 << LCD_RS);   /* RS = 1: data mode        */
    LCD_CTRL &= ~(1 << LCD_EN);   /* EN LOW before data       */
    LCD_DATA = Reverse_Byte(data); /* Reverse for wiring PA0=D7..PA7=D0 */
    _delay_us(5);                  /* Data setup time          */
    LCD_PulseEnable();
    _delay_ms(2);                  /* Character write time     */
}

/* -------------------------------------------------------
 *  LCD Initialization - Proper HD44780 8-bit sequence
 *  FIX: Was sending 0x38 only once. HD44780 requires
 *       sending Function Set 3 times during power-up
 *       to guarantee 8-bit mode regardless of prior state.
 * ------------------------------------------------------- */
void LCD_Init(void)
{
    /* Set PC0 (EN) and PC2 (RS) as output */
    LCD_CTRL_DDR |= (1 << LCD_RS) | (1 << LCD_EN);
    LCD_DATA_DDR  = 0xFF;       /* Full Port A as output for D0-D7 */

    /* Start with EN and RS both LOW */
    LCD_CTRL &= ~((1 << LCD_RS) | (1 << LCD_EN));
    LCD_DATA   = 0x00;

    _delay_ms(100);             /* Long power-up wait for Proteus  */

    /* Step 1: Send 0x38 three times to lock in 8-bit mode
       Each with generous delay - critical for HD44780 startup  */
    LCD_CTRL &= ~(1 << LCD_RS); /* RS = LOW for all init commands */

    LCD_DATA = Reverse_Byte(0x38);
    LCD_PulseEnable();
    _delay_ms(10);

    LCD_DATA = Reverse_Byte(0x38);
    LCD_PulseEnable();
    _delay_ms(10);

    LCD_DATA = Reverse_Byte(0x38);
    LCD_PulseEnable();
    _delay_ms(10);

    /* Step 2: Display OFF */
    LCD_Command(0x08);

    /* Step 3: Clear Display - needs at least 1.64ms */
    LCD_Command(0x01);
    _delay_ms(10);

    /* Step 4: Entry Mode - cursor increments, no display shift */
    LCD_Command(0x06);

    /* Step 5: Display ON, cursor OFF, blink OFF */
    LCD_Command(0x0C);
    _delay_ms(5);
}

/* Print a null-terminated string at current cursor position */
void LCD_String(const char *str)
{
    while (*str)
        LCD_Data(*str++);
}

/* Set cursor to row (0 or 1), col (0-15) */
void LCD_SetCursor(unsigned char row, unsigned char col)
{
    unsigned char addr = (row == 0) ? (0x80 + col) : (0xC0 + col);
    LCD_Command(addr);
}

/* Clear the display and return cursor to home */
void LCD_Clear(void)
{
    LCD_Command(0x01);
    _delay_ms(10);              /* 10ms - extra safe for Proteus */
}

/* -------------------------------------------------------
 *  USART - RX only, 9600 baud, 8N1
 * ------------------------------------------------------- */
void USART_Init(void)
{
    UBRRH = 0;
    UBRRL = 51;  /* 8MHz / (16 * 9600) - 1 = 51 */
    UCSRB = (1 << RXEN);
    UCSRC = (1 << URSEL) | (1 << UCSZ1) | (1 << UCSZ0);
}

unsigned char USART_Receive(void)
{
    while (!(UCSRA & (1 << RXC)));
    return UDR;
}

/* -------------------------------------------------------
 *  Roll History Buffer
 *  Stores rolls for current turn, max 8 entries
 *  (Game logic allows max 3 sixes + 1 normal = 4 rolls)
 * ------------------------------------------------------- */
#define MAX_ROLLS 6  /* LCD line 1 = 16 chars: "P1: " = 4, each "N " = 2, so max 6 rolls fit */
unsigned char roll_history[MAX_ROLLS];
unsigned char roll_count = 0;

void Clear_History(void)
{
    roll_count = 0;
}

void Add_Roll(unsigned char dice)
{
    if (roll_count < MAX_ROLLS)
        roll_history[roll_count++] = dice;
}

/* -------------------------------------------------------
 *  LCD Display
 *  Line 1: "P1: 3 5 6 2"   (player label + roll history)
 *  Line 2: status message
 * ------------------------------------------------------- */
void Show_LCD(unsigned char player, unsigned char status)
{
    LCD_Clear();

    /* --- Line 1: Player label + roll history --- */
    LCD_SetCursor(0, 0);
    LCD_Data('P');
    LCD_Data('0' + player);    /* 'P1' or 'P2' */
    LCD_Data(':');
    LCD_Data(' ');

    /* Print each rolled number separated by space
       Issue 7: always print trailing space for clean separation
       Issue 10: cap display at MAX_ROLLS to prevent overflow     */
    unsigned char i;
    for (i = 0; i < roll_count && i < MAX_ROLLS; i++) {
        LCD_Data('0' + roll_history[i]);
        LCD_Data(' ');  /* always space after each number */
    }

    /* --- Line 2: Status message --- */
    LCD_SetCursor(1, 0);
    switch (status)
    {
        case STATUS_EXTRA:
            LCD_String("Roll Again!     ");
            break;

        case STATUS_NORMAL:
            LCD_String("Turn Done!      ");
            break;

        case STATUS_ELIM:
            LCD_String("ELIMINATED!     ");
            break;

        case STATUS_RESET:
            LCD_String("Press Button... ");
            break;

        default:
            break;
    }
}

/* -------------------------------------------------------
 *  MAIN
 * ------------------------------------------------------- */
int main(void)
{
    USART_Init();
    LCD_Init();

    /* Welcome screen */
    LCD_SetCursor(0, 0);
    LCD_String("  Dice  Roller  ");
    LCD_SetCursor(1, 0);
    LCD_String(" Press to Start ");

    /* Packet receive variables */
    unsigned char dice, player, status, end_byte;

    /* ===================== Main Loop ===================== */
    while (1)
    {
        /* Wait for valid packet start byte */
        if (USART_Receive() == PACKET_START)
        {
            dice     = USART_Receive();
            player   = USART_Receive();
            status   = USART_Receive();
            end_byte = USART_Receive();

            /* Only process if end byte is valid */
            if (end_byte == PACKET_END)
            {
                if (status == STATUS_RESET)
                {
                    /* New turn: clear roll history, show ready state */
                    Clear_History();
                    Show_LCD(player, STATUS_RESET);
                }
                else
                {
                    /* Add this roll to history, update LCD */
                    Add_Roll(dice);
                    Show_LCD(player, status);
                }
            }
        }
    }

    return 0;
}





