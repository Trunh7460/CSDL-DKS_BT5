#include "stm32f4xx.h"
#include <stdio.h>

/* Khai báo biến toàn cục */
volatile uint32_t product_count = 0;
uint32_t target_pwm = 0;
uint32_t current_pwm = 0;
const uint32_t step_resolution = 50; // Mỗi bước thay đổi 5% (50 đơn vị trong 1000)

/* --- 1. HÀM DELAY SỬ DỤNG HARDWARE TIMER (TIM2) --- */
void Timer2_Delay_Init(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;   // Bật Clock cho TIM2
    TIM2->PSC = 16 - 1;                   // Chia clock 16MHz/16 = 1MHz (1 tick = 1us)
    TIM1->ARR = 0xFFFFFFFF;               // Max range 32-bit
    TIM2->CR1 |= TIM_CR1_CEN;             // Bật Timer
}

void delay_ms(uint32_t ms) {
    uint32_t start_time = TIM2->CNT;
    uint32_t ticks_to_wait = ms * 1000;   // Chuyển ms sang us
    // Đợi cho đến khi khoảng cách giữa hiện tại và lúc bắt đầu đủ lớn
    // Đây là cách dùng Timer Counter chuyên nghiệp, không gây treo CPU bởi vòng lặp tính toán
    while ((TIM2->CNT - start_time) < ticks_to_wait);
}

/* --- 2. CẤU HÌNH UART2 (GỬI DỮ LIỆU QUA ST-LINK) --- */
void UART2_Init(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    GPIOA->MODER |= (2U << (2 * 2));      // PA2: AF mode
    GPIOA->AFR[0] |= (7U << (2 * 4));     // AF7 cho UART2

    USART2->BRR = 0x008B;                 // 115200 baud @ 16MHz
    USART2->CR1 |= USART_CR1_TE | USART_CR1_UE;
}

void UART_Print(char *str) {
    while (*str) {
        while (!(USART2->SR & USART_SR_TXE));
        USART2->DR = *str++;
    }
}

/* --- 3. CẤU HÌNH PWM TIM1 (CHÂN PA8) --- */
void TIM1_PWM_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;
    GPIOA->MODER |= (2U << (8 * 2));      // PA8: AF mode
    GPIOA->AFR[1] |= (1U << (0 * 4));     // AF1 cho TIM1_CH1

    TIM1->PSC = 16 - 1;                   // 1MHz
    TIM1->ARR = 1000 - 1;                 // 1kHz Frequency
    TIM1->CCMR1 |= (6U << 4);             // PWM mode 1
    TIM1->CCER |= TIM_CCER_CC1E;          // Enable Channel 1
    TIM1->BDTR |= TIM_BDTR_MOE;           // Main Output Enable
    TIM1->CR1 |= TIM_CR1_CEN;
}

/* --- 4. CẤU HÌNH NGẮT NGOÀI EXTI (PA0, PA1) --- */
void EXTI_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    SYSCFG->EXTICR[0] &= ~(0xFF);         // Chọn Port A cho EXTI0, EXTI1

    EXTI->IMR |= (1 << 0) | (1 << 1);     // Unmask
    EXTI->RTSR |= (1 << 0) | (1 << 1);    // Kích hoạt cạnh lên
    EXTI->FTSR |= (1 << 1);               // Kích hoạt thêm cạnh xuống cho PA1

    NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_EnableIRQ(EXTI1_IRQn);
}

/* --- 5. QUẢN LÝ NGẮT (HANDLERS) --- */
void EXTI0_IRQHandler(void) {
    if (EXTI->PR & (1 << 0)) {
        product_count++;                  // Đếm sản phẩm (PA0)
        EXTI->PR |= (1 << 0);             // Xóa cờ ngắt
    }
}

void EXTI1_IRQHandler(void) {
    if (EXTI->PR & (1 << 1)) {
        GPIOA->ODR ^= (1 << 4);           // Đổi trạng thái Output PA4
        EXTI->PR |= (1 << 1);             // Xóa cờ ngắt
    }
}

/* --- CHƯƠNG TRÌNH CHÍNH --- */
int main(void) {
    /* Khởi tạo GPIO PA4 làm Output */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    GPIOA->MODER |= (1U << (4 * 2));

    /* Khởi tạo toàn bộ các khối chức năng */
    Timer2_Delay_Init();
    UART2_Init();
    TIM1_PWM_Init();
    EXTI_Init();

    char buffer[100];

    while (1) {
            // Lấy mẫu mỗi 5 giây
            delay_ms(5000);

            /* 1. XÁC ĐỊNH MỤC TIÊU (TARGET) DỰA TRÊN SỐ LƯỢNG HÀNG */
            if (product_count == 0)      target_pwm = 0;
            else if (product_count < 5)  target_pwm = 400; // 40%
            else if (product_count < 10) target_pwm = 700; // 70%
            else                         target_pwm = 950; // 95%

            /* 2. LOGIC LÀM MƯỢT (SMOOTHING) */
            // Thay vì gán thẳng, ta tiến dần đến Target để tạo độ trễ
            // Quá trình này mô phỏng quán tính của hệ thống
            while (current_pwm != target_pwm) {
                if (current_pwm < target_pwm) {
                    current_pwm += step_resolution;
                    if (current_pwm > target_pwm) current_pwm = target_pwm;
                } else {
                    current_pwm -= step_resolution;
                    if (current_pwm < target_pwm) current_pwm = target_pwm;
                }

                TIM1->CCR1 = current_pwm; // Cập nhật thanh ghi PWM
                delay_ms(20); // Độ trễ nhỏ giữa mỗi bước tăng/giảm (20ms * 40 bước = 0.8s để đổi mức)
            }

            /* 3. GỬI DỮ LIỆU */
            sprintf(buffer, "San pham/5s: %lu | PWM Duty: %lu%%\r\n", product_count, current_pwm/10);
            UART_Print(buffer);

            product_count = 0; // Reset counter cho chu kỳ mới
        }
}
