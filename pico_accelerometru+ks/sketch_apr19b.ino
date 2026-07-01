#include <stdint.h>

#define IO_BANK0_BASE   0x40014000
#define I2C0_BASE       0x40044000
#define RESETS_BASE     0x4000c000
#define SIO_BASE        0xd0000000
#define PADS_BANK0_BASE 0x4001c000

#define IC_TAR      (volatile uint32_t *)(I2C0_BASE + 0x0c)
#define IC_DATA_CMD (volatile uint32_t *)(I2C0_BASE + 0x10)
#define IC_STATUS   (volatile uint32_t *)(I2C0_BASE + 0x70)
#define I2C_READ_CMD (1 << 8)
#define CLOCK_MICROS (volatile uint32_t *)(0x40054000 + 0x0c)

#define GPIO_OE_SET  0x24
#define GPIO_OUT_SET 0x14
#define GPIO_OUT_CLR 0x18
#define GPIO_IN_REG  0x04

#define BUZZER_ON    (1 << 15)
#define LED_PIN      (1 << 25)
#define KSWITCH_PRES (1 << 10)

void wait_us(uint32_t us){
    uint32_t t0 = *CLOCK_MICROS;
    while(*CLOCK_MICROS - t0 < us);
}
void wait_ms(uint32_t ms){
    wait_us(ms*1000);
}

// nibble pt lcd, cu enable pulse
void lcd_nib(uint8_t data){
    while(!(*IC_STATUS & (1<<1)));
    *IC_DATA_CMD = data | 0x04; // en=1
    while(!(*IC_STATUS & (1<<1)));
    *IC_DATA_CMD = data & ~0x04; // en=0, acum se scrie
}

void lcd_byte(uint8_t val, uint8_t mode){
    *IC_TAR = 0x27;
    uint8_t bl = 0x08; //backlight mereu pornit

    uint8_t hi = (val & 0xF0) | mode | bl;
    uint8_t lo = ((val<<4) & 0xF0) | mode | bl;

    lcd_nib(hi);
    lcd_nib(lo);
}

void lcd_init(){
    wait_ms(50);
    uint8_t bl = 0x08;

    lcd_nib(0x30|bl);
    wait_ms(5);
    lcd_nib(0x30|bl);
    wait_us(200);
    lcd_nib(0x30|bl);
    lcd_nib(0x20|bl); //trecem pe 4 biti

    lcd_byte(0x28,0); //2 linii
    lcd_byte(0x0C,0); //display on, fara cursor
    lcd_byte(0x01,0); //clear
    wait_ms(2); //clear are nevoie de mai mult timp, altfel bugueste
}

int16_t read_x(){
    *IC_TAR = 0x53;

    *IC_DATA_CMD = 0x32;
    *IC_DATA_CMD = I2C_READ_CMD;
    *IC_DATA_CMD = 0x33;
    *IC_DATA_CMD = I2C_READ_CMD;

    while(!(*IC_STATUS & (1<<3)));
    uint32_t lsb = *IC_DATA_CMD & 0xFF;
    while(!(*IC_STATUS & (1<<3)));
    uint32_t msb = *IC_DATA_CMD & 0xFF;

    return (int16_t)((msb<<8)|lsb);
}

int main(){
    // reset i2c + io bank
    *(volatile uint32_t*)(RESETS_BASE) &= ~((1<<5)|(1<<3));

    // muxing pini
    *(volatile uint32_t*)(IO_BANK0_BASE+0xcc) = 5; // led
    *(volatile uint32_t*)(IO_BANK0_BASE+0x24) = 3; // sda
    *(volatile uint32_t*)(IO_BANK0_BASE+0x2c) = 3; // scl
    *(volatile uint32_t*)(IO_BANK0_BASE+0x7c) = 5; // buzzer
    *(volatile uint32_t*)(IO_BANK0_BASE+0x54) = 5; // buton

    *(volatile uint32_t*)(PADS_BANK0_BASE+0x2c) = (1<<3); // pull-up buton

    *(volatile uint32_t*)(I2C0_BASE+0x6c) = 0;
    *(volatile uint32_t*)(I2C0_BASE+0x00) = 0x61; // master, fast mode
    *(volatile uint32_t*)(I2C0_BASE+0x6c) = 1;

    lcd_init();

    volatile uint32_t *oe  = (volatile uint32_t*)(SIO_BASE+GPIO_OE_SET);
    volatile uint32_t *out_set = (volatile uint32_t*)(SIO_BASE+GPIO_OUT_SET);
    volatile uint32_t *out_clr = (volatile uint32_t*)(SIO_BASE+GPIO_OUT_CLR);
    volatile uint32_t *in_reg  = (volatile uint32_t*)(SIO_BASE+GPIO_IN_REG);

    *oe = BUZZER_ON | LED_PIN;

    while(1){
        int16_t x = read_x();
        uint32_t pins = *in_reg;

        //daca acceleratia trece pragul sau butonul e apasat -> alarma
        if(x > 5000 || x < -5000 || !(pins & KSWITCH_PRES)){
            *out_set = BUZZER_ON | LED_PIN;
        } else {
            *out_clr = BUZZER_ON | LED_PIN;
        }
    }
    return 0;
}