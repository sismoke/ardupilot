#include <AP_HAL/AP_HAL.h>

#if CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_NAVIO || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_NAVIO2 || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_EDGE || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_ERLEBRAIN2 || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_BH || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_DARK || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_PXFMINI || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_NAVIGATOR || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_OBAL_V1 || \
    CONFIG_HAL_BOARD_SUBTYPE == HAL_BOARD_SUBTYPE_LINUX_CANZERO



#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "Util.h"
#include "Util_RPI.h"


#define RPI_RPI0_DMA_BASE_PHYS_ADDR 0x20007000
#define RPI_RPI0_CLK_BASE_PHYS_ADDR 0x20101000
#define RPI_RPI0_PCM_BASE_PHYS_ADDR 0x20203000

#define RPI_RPI1_DMA_BASE_PHYS_ADDR 0x20007000
#define RPI_RPI1_CLK_BASE_PHYS_ADDR 0x20101000
#define RPI_RPI1_PCM_BASE_PHYS_ADDR 0x20203000

#define RPI_RPI2_DMA_BASE_PHYS_ADDR 0x3F007000
#define RPI_RPI2_CLK_BASE_PHYS_ADDR 0x3F101000
#define RPI_RPI2_PCM_BASE_PHYS_ADDR 0x3F203000

#define RPI_RPI3_DMA_BASE_PHYS_ADDR 0x3F007000
#define RPI_RPI3_CLK_BASE_PHYS_ADDR 0x3F101000
#define RPI_RPI3_PCM_BASE_PHYS_ADDR 0x3F203000

#define RPI_RPI4_DMA_BASE_PHYS_ADDR 0xFE007000
#define RPI_RPI4_CLK_BASE_PHYS_ADDR 0xFE101000 
#define RPI_RPI4_PCM_BASE_PHYS_ADDR 0xFE203000

#define RPI_CLK_LEN         0xA8
#define RPI_PCM_LEN         0x24


#define RPI_PCM_CS_A        (0x00/4)
#define RPI_PCM_FIFO_A      (0x04/4)
#define RPI_PCM_MODE_A      (0x08/4)
#define RPI_PCM_RXC_A       (0x0c/4)
#define RPI_PCM_TXC_A       (0x10/4)
#define RPI_PCM_DREQ_A      (0x14/4)
#define RPI_PCM_INTEN_A     (0x18/4)
#define RPI_PCM_INT_STC_A   (0x1c/4)
#define RPI_PCM_GRAY        (0x20/4)

#define RPI_PCMCLK_CNTL     0x26
#define RPI_PCMCLK_DIV      0x27

#define RPI_PLL_CLK         50000
#define RPI4_PLL_CLK        70000


extern const AP_HAL::HAL &hal;

using namespace Linux;

UtilRPI::UtilRPI()
{
    _get_board_type_using_peripheral_base ();
}


// 
// previous appraoch was using /proc/device-tree/system/linux,revision
// now we use /proc/device-tree/soc/ranges see: https://forums.raspberrypi.com//viewtopic.php?t=244031
void UtilRPI::_get_board_type_using_peripheral_base() 
{
    FILE *fp;
    uint32_t base=0x00;
    unsigned char buf[32];
    _linux_board_version = LINUX_BOARD_TYPE::UNKNOWN_BOARD;
    fp = fopen("/proc/device-tree/soc/ranges" , "rb");

    // If fp returns NULL (which means ranges file not found), begin second detection stage.
    // This method successfully tested at RPi 5 and RPi Z2, which have different soc folder names. 
    if (!fp) {
        const char *base_path = "/proc/device-tree";
        DIR *dir = opendir(base_path);
        if (!dir) {
            printf("device-tree directory not found \r\n");
            return ;
        }

        struct dirent *entry;
        char ranges_path[256] {};

        while ((entry = readdir(dir)) != nullptr) {
            if (strncmp(entry->d_name, "soc", 4) == 0) {
                snprintf(ranges_path, sizeof(ranges_path), "%s/%s/ranges", base_path, entry->d_name);
                break;
            }
        }
        closedir(dir);

        if (ranges_path[0] == 0) {
            printf("\"ranges\" file not found \r\n");
            return ;
        }

        fp = fopen(ranges_path, "rb");
    }

    
    if (fp) {
        const uint16_t len = fread(buf, 1, sizeof(buf), fp);
        if (len >= 8) {
            base = buf[4]<<24 | buf[5]<<16 | buf[6]<<8 | buf[7];
            if (!base)
                base = buf[8]<<24 | buf[9]<<16 | buf[10]<<8 | buf[11];
            if (!base)
                base = buf[8]<<24 | buf[9]<<16 | buf[10]<<8 | buf[11];
            if (!base && (len>15))
                base = buf[12]<<24 | buf[13]<<16 | buf[14]<<8 | buf[15];
            
        }
        fclose(fp);
    }

    switch (base) {
        case 0x0:
            _linux_board_version = LINUX_BOARD_TYPE::UNKNOWN_BOARD;
            printf("Cannot detect board-type \r\n");
        break;
        case 0x10:
            _linux_board_version = LINUX_BOARD_TYPE::RPI_5;
            printf("RPI 5 \r\n");
        break;
        case 0x20000000:
            _linux_board_version = LINUX_BOARD_TYPE::RPI_ZERO_1;
            printf("RPI Zero / 1 \r\n");
            pcm_reg_mmap = (uint32_t *)map_peripheral(RPI_RPI1_PCM_BASE_PHYS_ADDR, RPI_PCM_LEN);
            clk_reg_mmap = (uint32_t *)map_peripheral(RPI_RPI1_CLK_BASE_PHYS_ADDR, RPI_CLK_LEN);
        break;
        case 0x3f000000:
            _linux_board_version = LINUX_BOARD_TYPE::RPI_2_3_ZERO2;
            printf("RPI 2, 3 or Zero-2 \r\n");
            pcm_reg_mmap = (uint32_t *)map_peripheral(RPI_RPI2_PCM_BASE_PHYS_ADDR, RPI_PCM_LEN);
            clk_reg_mmap = (uint32_t *)map_peripheral(RPI_RPI2_CLK_BASE_PHYS_ADDR, RPI_CLK_LEN);
        break;
        case 0xfe000000:
            _linux_board_version = LINUX_BOARD_TYPE::RPI_4;
            printf("RPI 4 \r\n");
            pcm_reg_mmap = (uint32_t *)map_peripheral(RPI_RPI4_PCM_BASE_PHYS_ADDR, RPI_PCM_LEN);
            clk_reg_mmap = (uint32_t *)map_peripheral(RPI_RPI4_CLK_BASE_PHYS_ADDR, RPI_CLK_LEN);
        break;
        case 0x40000000:
            _linux_board_version = LINUX_BOARD_TYPE::ALLWINNWER_H616;
            printf("AllWinner-H616 \r\n");
        break;
        default:
            printf("Unknown board \n\r");
            printf("Peripheral base address is %x\n", base);
    }

    

    return ;
}

LINUX_BOARD_TYPE UtilRPI::detect_linux_board_type() const
{
    return _linux_board_version;
}

// Map peripheral to virtual memory
void * UtilRPI::map_peripheral(uint32_t base, uint32_t len)
{
    int fd = open("/dev/mem", O_RDWR | O_CLOEXEC);
    void *vaddr;

    if (fd < 0) {
        printf("Failed to open /dev/mem: %m\n");
        printf("Make sure that CONFIG_STRICT_DEVMEM is disabled\n");
        return nullptr;
    }
    vaddr = mmap(nullptr, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, base);
    if (vaddr == MAP_FAILED) {
        printf("rpio-pwm: Failed to map peripheral at 0x%08x: %m\n", base);
        exit(-1);
    }

    close(fd);
    return vaddr;
}

void UtilRPI::reinit_PCM()
{
    pcm_reg[RPI_PCM_CS_A] = 1;                                          // Disable Rx+Tx, Enable PCM block
    hal.scheduler->delay_microseconds(100);
    clk_reg[RPI_PCMCLK_CNTL] = 0x5A000006;                              // Source=PLLD (500MHz)
    hal.scheduler->delay_microseconds(100);
    if (_linux_board_version != LINUX_BOARD_TYPE::RPI_4) {
        // Set pcm div for BCM2835 500MHZ clock. If we need to configure DMA frequency.
        clk_reg[RPI_PCMCLK_DIV] = 0x5A000000 | ((RPI_PLL_CLK/UTIL_RPI_DMA_SAMPLE_FREQ)<<12);
    }
    else {
        // RPI-4
        // Set pcm div for BCM2711 700MHz clock. If we need to configure DMA frequency.
        clk_reg[RPI_PCMCLK_DIV] = 0x5A000000 | ((RPI4_PLL_CLK/UTIL_RPI_DMA_SAMPLE_FREQ)<< 12);
    }
    hal.scheduler->delay_microseconds(100);
    clk_reg[RPI_PCMCLK_CNTL] = 0x5A000016;                              // Source=PLLD and enable
    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_TXC_A] = 0<<31 | 1<<30 | 0<<20 | 0<<16;             // 1 channel, 8 bits
    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_RXC_A] = 0<<31 | 1<<30 | 0<<20 | 0<<16;             // 1 channel, 8 bits
    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_MODE_A] = (10 - 1) << 10;                           //PCM mode 0b0010010000000000
    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_CS_A] |= 1<<4 | 1<<3;                               // Clear FIFOs
    hal.scheduler->delay_microseconds(100);
    // DMA DREQ levels: assert DREQ when TXFIFO empty, RXFIFO has one sample and never assert AXI Panic
    pcm_reg[RPI_PCM_DREQ_A] = 0<<24 | 1<<8 | 127<<16 | 0<<0;
    hal.scheduler->delay_microseconds(100);
    // preload TXFIFO with one sample so that first DREQ arrives only after the TXON bit is set
    pcm_reg[RPI_PCM_FIFO_A] = 0;
    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_CS_A] |= 1<<9;                                      // Enable DMA DREQ
}

void UtilRPI::PCM_entx()
{
    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_CS_A] |= 1<<2;                                      // Enable Tx
    hal.scheduler->delay_microseconds(100);
}

void UtilRPI::PCM_enrx()
{

    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_CS_A] |= 1<<1;                                      // Enable Rx
    hal.scheduler->delay_microseconds(100);
}

void UtilRPI::PCM_distx()
{
    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_CS_A] &= ~(((uint32_t)1)<<2);                       // Disable Tx
    hal.scheduler->delay_microseconds(100);
}

void UtilRPI::PCM_disrx()
{

    hal.scheduler->delay_microseconds(100);
    pcm_reg[RPI_PCM_CS_A] &= ~(((uint32_t)1)<<1);                       // EDisable Rx
    hal.scheduler->delay_microseconds(100);
}

#endif

