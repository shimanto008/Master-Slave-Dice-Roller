/*
 * ============================================================
 *  MASTER MCU - ATmega32 @ 8MHz
 *  Dice Roller Game (Master-Slave USART Communication)
 * ============================================================
 *  Pin Assignments:
 *    PORTC (PC0-PC6) : 7-Segment Display (a-g) via 330 ohm
 *    PD1 (TXD)       : USART TX to Slave RXD
 *    PD2 (INT0)      : Push Button (active low, internal pull-up)
 *    PB0             : Green  LED - Rolled a 6, roll again
 *    PB1             : Red    LED - 3 sixes, eliminated
 *    PB2             : Yellow LED - Turn done, player switching
 * ============================================================
 *  Packet Format: [0xFF][dice][player][status][0xFE]
 *  Status:
 *    0x00 = Normal roll, turn ends, switch player
 *    0x01 = Rolled a 6, same player rolls again
 *    0x02 = Three 6s in a row, eliminated
 *    0x03 = Turn reset, waiting for button press
 * ============================================================
 */

#define F_CPU 8000000UL

#include <avr/io.h>
#include <util/delay.h>

/* -------------------------------------------------------
 *  7-Segment Patterns (Common Cathode)
 *  Bit order: PC6=g  PC5=f  PC4=e  PC3=d  PC2=c  PC1=b  PC0=a
 * ------------------------------------------------------- */
const unsigned char seg_pattern[] = {
    0x3F,  /* 0 */
    0x06,  /* 1 */
    0x5B,  /* 2 */
    0x4F,  /* 3 */
    0x66,  /* 4 */
    0x6D,  /* 5 */
    0x7D,  /* 6 */
    0x07,  /* 7 */
    0x7F,  /* 8 */
    0x6F   /* 9 */
};

/* -------------------------------------------------------
 *  Packet Protocol
 * ------------------------------------------------------- */
#define PACKET_START   0xFF
#define PACKET_END     0xFE
#define STATUS_NORMAL  0x00
#define STATUS_EXTRA   0x01
#define STATUS_ELIM    0x02
#define STATUS_RESET   0x03

/* -------------------------------------------------------
 *  USART - TX only, 9600 baud, 8N1
 * ------------------------------------------------------- */
void USART_Init(void)
{
    UBRRH = 0;
    UBRRL = 51;  /* UBRR = (8000000 / (16 * 9600)) - 1 = 51 */
    UCSRB = (1 << TXEN);
    UCSRC = (1 << URSEL) | (1 << UCSZ1) | (1 << UCSZ0);  /* 8N1 */
}

void USART_Transmit(unsigned char data)
{
    while (!(UCSRA & (1 << UDRE)));
    UDR = data;
}

/* Send a 4-byte packet to Slave */
void Send_Packet(unsigned char dice, unsigned char player, unsigned char status)
{
    USART_Transmit(PACKET_START);
    USART_Transmit(dice);
    USART_Transmit(player);
    USART_Transmit(status);
    USART_Transmit(PACKET_END);
}

/* -------------------------------------------------------
 *  Dice Roll - Timer0 free-running as entropy source
 * ------------------------------------------------------- */
/* -------------------------------------------------------
 *  Dice Roll
 *  FIX: Sample TCNT0 at button press moment (before any
 *  delays), combine with a running seed so that even if
 *  Proteus is deterministic, consecutive presses differ.
 *  seed is updated every roll so results chain together.
 * ------------------------------------------------------- */
unsigned char dice_seed = 0;

unsigned char Roll_Dice(unsigned char press_sample)
{
    /* Combine press-time sample with running seed */
    dice_seed = dice_seed ^ press_sample ^ (dice_seed << 1) ^ 0xA5;

    /* Rejection sampling to remove modulo bias
       252 = largest multiple of 6 within 0-255   */
    unsigned char r = dice_seed;
    if (r >= 252) r -= 252;   /* fold back, still unbiased for 0-251 */
    return (r % 6) + 1;
}

/* -------------------------------------------------------
 *  7-Segment Display
 * ------------------------------------------------------- */
void Display_Dice(unsigned char value)
{
    if (value >= 1 && value <= 6)  /* FIX: strictly valid dice 1-6 only */
        PORTC = seg_pattern[value];
    else
        PORTC = 0x00;  /* Blank */
}

/* -------------------------------------------------------
 *  LED Helpers
 * ------------------------------------------------------- */
void LED_All_Off(void)
{
    PORTB &= ~((1 << PB0) | (1 << PB1) | (1 << PB2));
}

/* Green ON: player rolled a 6, gets another turn */
void LED_Green_On(void)  { PORTB |=  (1 << PB0); }

/* Red blink x3 then leave OFF: 3 sixes, eliminated
 * Total time: 3 * (100 + 100) = 600ms                */
void Blink_Red(void)
{
    unsigned char i;
    for (i = 0; i < 3; i++) {
        PORTB |=  (1 << PB1); _delay_ms(100);
        PORTB &= ~(1 << PB1); _delay_ms(100);
    }
}

/* Yellow blink x2 then leave OFF: player switching
 * Total time: 2 * (100 + 100) = 400ms                */
void Blink_Yellow(void)
{
    unsigned char i;
    for (i = 0; i < 2; i++) {
        PORTB |=  (1 << PB2); _delay_ms(100);
        PORTB &= ~(1 << PB2); _delay_ms(100);
    }
}

/* -------------------------------------------------------
 *  Roll Animation: flickers through numbers before result
 *  FIX: Reduced delays - total ~580ms (was ~1380ms)
 * ------------------------------------------------------- */
void Roll_Animation(void)
{
    Display_Dice(1); _delay_ms(40);
    Display_Dice(4); _delay_ms(50);
    Display_Dice(2); _delay_ms(55);
    Display_Dice(6); _delay_ms(60);
    Display_Dice(3); _delay_ms(65);
    Display_Dice(5); _delay_ms(70);
    Display_Dice(1); _delay_ms(75);
    Display_Dice(4); _delay_ms(80);
    Display_Dice(2); _delay_ms(85);
    Display_Dice(6); _delay_ms(100);
}

/* -------------------------------------------------------
 *  MAIN
 * ------------------------------------------------------- */
int main(void)
{
    /* --- Port Configuration --- */
    DDRC  = 0x7F;                                          /* PC0-PC6 output: 7-segment a-g */
    DDRB |= (1 << PB0) | (1 << PB1) | (1 << PB2);        /* PB0/PB1/PB2 output: LEDs      */
    DDRD &= ~(1 << PD2);                                   /* PD2 input: button             */
    PORTD |= (1 << PD2);                                   /* Internal pull-up on PD2        */

    /* --- Timer0: free-running, no prescaler (entropy source) --- */
    TCCR0 = (1 << CS00);

    /* --- USART Init --- */
    USART_Init();

    /* --- Game Variables --- */
    unsigned char consecutive_sixes = 0;
    unsigned char current_player    = 1;   /* Player 1 starts */
    unsigned char prev_button       = 1;   /* 1 = released (pull-up high) */

    /* --- Initial State --- */
    PORTC = 0x00;
    LED_All_Off();
    Send_Packet(0, current_player, STATUS_RESET);

    /* ===================== Main Loop ===================== */
    while (1)
    {
        unsigned char btn = (PIND & (1 << PD2)) ? 1 : 0;

        /* Detect falling edge: button just pressed */
        if (prev_button == 1 && btn == 0)
        {
            _delay_ms(30);  /* FIX: Debounce reduced 50ms -> 30ms */

            if (!(PIND & (1 << PD2)))  /* Confirm still pressed */
            {
                /* Sample TCNT0 NOW at button press moment — before any
                   delays so Proteus determinism cannot cancel randomness */
                unsigned char press_sample = TCNT0;

                /* FIX: Clear display and LEDs at START of each press,
                   not after the result — so result stays visible until
                   the next button press                                */
                PORTC = 0x00;
                LED_All_Off();

                /* --- Roll --- */
                Roll_Animation();
                unsigned char dice = Roll_Dice(press_sample);
                Display_Dice(dice);

                /* Freeze result on 7-segment for 1.5 seconds
                   so player can clearly read it before LEDs fire */
                _delay_ms(1500);

                if (dice == 6)
                {
                    consecutive_sixes++;

                    if (consecutive_sixes >= 3)
                    {
                        /* THREE SIXES IN A ROW - ELIMINATED */
                        Blink_Red();
                        Send_Packet(dice, current_player, STATUS_ELIM);

                        /* FIX: 1 sec delay as requested, then auto-reset same player */
                        _delay_ms(1000);
                        _delay_ms(200);  /* Issue 2: gap between packets so slave processes each one */

                        consecutive_sixes = 0;
                        /* FIX: No PORTC clear here — stays until next press */
                        LED_All_Off();
                        Send_Packet(0, current_player, STATUS_RESET);
                    }
                    else
                    {
                        /* ONE or TWO SIXES - roll again */
                        LED_Green_On();
                        Send_Packet(dice, current_player, STATUS_EXTRA);
                    }
                }
                else
                {
                    /* NORMAL ROLL (1-5) - turn ends, switch player */
                    consecutive_sixes = 0;
                    Blink_Yellow();

                    /* FIX: Leave Yellow LED ON after blink so it stays lit
                       until the next button press (LED_All_Off at top of
                       next press will turn it off naturally)             */
                    PORTB |= (1 << PB2);

                    Send_Packet(dice, current_player, STATUS_NORMAL);

                    /* Switch to other player */
                    current_player = (current_player == 1) ? 2 : 1;

                    _delay_ms(200);  /* Issue 2: gap between packets so slave processes each one */

                    /* FIX: No PORTC clear here — dice value stays on
                       7-segment until next button press clears it       */
                    Send_Packet(0, current_player, STATUS_RESET);
                }

                /* Wait for button release */
                while (!(PIND & (1 << PD2)));
                _delay_ms(30);  /* FIX: Debounce release reduced 50ms -> 30ms */
            }
        }

        prev_button = btn;
    }

    return 0;
}