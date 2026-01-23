#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/interrupt.h>
#include <linux/printk.h>
#include <linux/version.h>
#include <asm/errno.h>
#include <linux/jiffies.h>
#include <linux/workqueue.h>

#define DEVICE_NAME "gpio_led"
#define GPIO_BASE 512
#define GPIO_LED (GPIO_BASE + 17)
#define GPIO_TOUCH (GPIO_BASE + 27)

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Cool");
MODULE_DESCRIPTION("GPIO interrupt driver");

static unsigned int irq_number; // Used to store the converted IRQ number
static bool led_state = 0; // Record whether the LED is currently on or off
static unsigned long last_interrupt_time = 0;

void change_state(struct work_struct *work) {
    led_state ^= 1;
    gpio_set_value(GPIO_LED, led_state);
    enable_irq(irq_number);
    printk(KERN_INFO "GPIO_TEST: Interrupt triggered! LED state: %d\n", led_state);
    printk(KERN_INFO "Worker context: %s, PID: %d\n", current->comm, current->pid);
}

DECLARE_WORK(wrq, change_state);

/**
 *  Interrupt Service Routine 
 *  When a touch sensor is pressed and an interrupt is triggered, 
 *  the CPU will jump in this function and execute it.  
 */
static irqreturn_t gpio_irq_handler(int irq, void *dev_id) {

    if ((jiffies - last_interrupt_time) < msecs_to_jiffies(200)) {
        return IRQ_HANDLED;
    }

    last_interrupt_time = jiffies;
    disable_irq_nosync(irq); //Don't use disable irq, it may cause deadlock.
    printk(KERN_INFO "Current context: %s, PID: %d\n", current->comm, current->pid);
    schedule_work(&wrq);
    return IRQ_HANDLED;
}

static int __init gpio_init(void) {
    int result = 0;
    printk(KERN_INFO "GPIO_TEST: Initializing...\n");

    if (!gpio_is_valid(GPIO_LED)) {
        printk(KERN_ERR "Invalid GPIO pin");
        return -ENODEV;
    }
    if(gpio_request(GPIO_LED, "led") < 0) {
        printk(KERN_ERR "Failed to request GPIO LED\n");
        return -EBUSY;
    }
    gpio_direction_output(GPIO_LED, 0);

    if(!gpio_is_valid(GPIO_TOUCH)) {
        printk(KERN_ERR "Invalid GPIO pin");
        gpio_free(GPIO_LED);
        return -ENODEV;
    }

    if(gpio_request(GPIO_TOUCH, "touch") < 0) {
        printk(KERN_ERR "Failed to request GPIO TOUCH\n");
        gpio_free(GPIO_LED);
        return -EBUSY;       
    }
    gpio_direction_input(GPIO_TOUCH);

    irq_number = gpio_to_irq(GPIO_TOUCH);
    printk(KERN_INFO "GPIO_TEST: The touch sensor is mapped to IRQ: %d\n", irq_number);

    int ret = request_irq(irq_number, gpio_irq_handler, IRQF_TRIGGER_RISING, DEVICE_NAME, NULL);
    if (ret < 0) {
        printk(KERN_ERR "Request_irq failed!..\n");
        gpio_free(GPIO_LED);
        gpio_free(GPIO_TOUCH);
        return ret;
    }

    return 0;
}

static void __exit gpio_exit(void) {
    printk(KERN_INFO "GPIO_TEST: Exiting...\n");

    cancel_work_sync(&wrq);

    free_irq(irq_number, NULL);
    gpio_set_value(GPIO_LED, 0);
    gpio_free(GPIO_LED);
    gpio_free(GPIO_TOUCH);
}

module_init(gpio_init);
module_exit(gpio_exit);