#pragma once

#include "Util.h"


#define UTIL_RPI_DMA_SAMPLE_FREQ     125

namespace Linux {

enum class LINUX_BOARD_TYPE: int {
	RPI_ZERO_1=0,
    RPI_2_3_ZERO2=1,
	RPI_4=2,
    RPI_5=3,
    ALLWINNWER_H616=100,
    UNKNOWN_BOARD=999
};

class UtilRPI : public Util {
public:
    UtilRPI();

    static UtilRPI *from(AP_HAL::Util *util) {
        return static_cast<UtilRPI*>(util);
    }

    /* return the Raspberry Pi version */
    LINUX_BOARD_TYPE detect_linux_board_type() const;
    void reinit_PCM();
    void PCM_entx();
    void PCM_enrx();
    void PCM_distx();
    void PCM_disrx();

protected:
    // Called in the constructor once
    void _get_board_type_using_peripheral_base();

private:
    void * map_peripheral(uint32_t base, uint32_t len);
    LINUX_BOARD_TYPE _linux_board_version = LINUX_BOARD_TYPE::UNKNOWN_BOARD;

    volatile uint32_t *pcm_reg_mmap = nullptr;
    volatile uint32_t *clk_reg_mmap = nullptr;
};

}
