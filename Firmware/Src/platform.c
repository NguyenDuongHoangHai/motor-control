#include "platform.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "stm32g474xx.h"

#define PLATFORM_PLL_M (4UL)
#define PLATFORM_PLL_N (85UL)
#define PLATFORM_SYSTEM_CLOCK_HZ (170000000UL)
#define PLATFORM_GPIO_MODE_ALTERNATE (2UL)
#define PLATFORM_GPIO_MODE_ANALOG (3UL)
#define PLATFORM_GPIO_SPEED_HIGH (3UL)

static bool platform_configure_system_clock(void)
{
    RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
    (void)RCC->APB1ENR1;

    PWR->CR1 = (PWR->CR1 & ~PWR_CR1_VOS) | PWR_CR1_VOS_0;
    PWR->CR5 &= ~PWR_CR5_R1MODE;
    while ((PWR->SR2 & PWR_SR2_VOSF) != 0UL)
    {
    }

    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY_4WS;
    if ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_4WS)
    {
        return false;
    }

    RCC->CR |= RCC_CR_HSION;
    while ((RCC->CR & RCC_CR_HSIRDY) == 0UL)
    {
    }

    RCC->CR &= ~RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) != 0UL)
    {
    }

    RCC->PLLCFGR = RCC_PLLCFGR_PLLSRC_HSI |
                   (PLATFORM_PLL_M << RCC_PLLCFGR_PLLM_Pos) |
                   (PLATFORM_PLL_N << RCC_PLLCFGR_PLLN_Pos) |
                   RCC_PLLCFGR_PLLREN;

    RCC->CR |= RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) == 0UL)
    {
    }

    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2 |
                               RCC_CFGR_SW)) |
                RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL)
    {
    }

    SystemCoreClock = PLATFORM_SYSTEM_CLOCK_HZ;
    return true;
}

static void platform_gpio_set_alternate_function(GPIO_TypeDef *port,
                                                  uint32_t pin,
                                                  uint32_t alternate_function)
{
    uint32_t register_index = pin / 8UL;
    uint32_t shift = (pin % 8UL) * 4UL;

    port->MODER = (port->MODER & ~(3UL << (pin * 2UL))) |
                  (PLATFORM_GPIO_MODE_ALTERNATE << (pin * 2UL));
    port->OSPEEDR = (port->OSPEEDR & ~(3UL << (pin * 2UL))) |
                    (PLATFORM_GPIO_SPEED_HIGH << (pin * 2UL));
    port->PUPDR &= ~(3UL << (pin * 2UL));

    if (register_index == 0UL)
    {
        port->AFR[0] = (port->AFR[0] & ~(0xFUL << shift)) |
                       (alternate_function << shift);
    }
    else
    {
        port->AFR[1] = (port->AFR[1] & ~(0xFUL << shift)) |
                       (alternate_function << shift);
    }
}

static void platform_gpio_set_analog(GPIO_TypeDef *port, uint32_t pin)
{
    port->MODER = (port->MODER & ~(3UL << (pin * 2UL))) |
                  (PLATFORM_GPIO_MODE_ANALOG << (pin * 2UL));
    port->PUPDR &= ~(3UL << (pin * 2UL));
}

static void platform_configure_motor_control_gpio(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN;
    (void)RCC->AHB2ENR;

    platform_gpio_set_alternate_function(GPIOA, 8UL, 6UL);  /* TIM1_CH1 */
    platform_gpio_set_alternate_function(GPIOB, 13UL, 6UL); /* TIM1_CH1N */
    platform_gpio_set_alternate_function(GPIOA, 9UL, 6UL);  /* TIM1_CH2 */
    platform_gpio_set_alternate_function(GPIOA, 12UL, 6UL); /* TIM1_CH2N */
    platform_gpio_set_alternate_function(GPIOA, 10UL, 6UL); /* TIM1_CH3 */
    platform_gpio_set_alternate_function(GPIOB, 15UL, 4UL); /* TIM1_CH3N */
    platform_gpio_set_alternate_function(GPIOB, 12UL, 6UL); /* TIM1_BKIN */

    platform_gpio_set_analog(GPIOA, 0UL); /* ADC12_IN1: prototype Phase A */
    platform_gpio_set_analog(GPIOA, 1UL); /* ADC12_IN2: prototype Phase B */
    platform_gpio_set_analog(GPIOA, 2UL); /* ADC12_IN3: prototype Phase C */
}

static void platform_initialize_timing_instrumentation(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0UL;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void platform_init(void)
{
    if (!platform_configure_system_clock())
    {
        __disable_irq();
        while (1)
        {
        }
    }

    platform_configure_motor_control_gpio();
    platform_initialize_timing_instrumentation();
}

uint32_t timing_instrumentation_begin(void)
{
    return DWT->CYCCNT;
}

uint32_t timing_instrumentation_elapsed_cycles(uint32_t start_cycle)
{
    return DWT->CYCCNT - start_cycle;
}

/* The prototype has no console or filesystem. */
int _close(int file)
{
    (void)file;
    errno = EBADF;
    return -1;
}

int _fstat(int file, struct stat *status)
{
    (void)file;
    status->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int file)
{
    (void)file;
    return 1;
}

int _lseek(int file, int pointer, int direction)
{
    (void)file;
    (void)pointer;
    (void)direction;
    errno = ESPIPE;
    return -1;
}

int _read(int file, char *buffer, int length)
{
    (void)file;
    (void)buffer;
    (void)length;
    errno = EAGAIN;
    return -1;
}

int _write(int file, const char *buffer, int length)
{
    (void)file;
    (void)buffer;
    (void)length;
    errno = EAGAIN;
    return -1;
}

void _exit(int status)
{
    (void)status;
    while (1)
    {
    }
}

int _getpid(void)
{
    return 1;
}

int _kill(int process, int signal)
{
    (void)process;
    (void)signal;
    errno = EINVAL;
    return -1;
}
