// Environmental monitor app
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "enviro.h"
#include "spi.h"
#include "display.h"
#include "touchpad.h"
#include "systick.h"

static enum {
    WAIT_INIT,
    GET_PARAMS,
    WAIT_PARAMS,
    TRIGGER_MEAS,
    WAIT_STATUS,
    MEAS_READY
} state;

#define READ 0x80

// SPI Transfers

// Environmental sensor write
typedef struct {
    uint8_t ctrl;   // Write command (RW=0) and 7-bit address
    uint8_t data;   // Write data byte
} EnvWrite_t;

// Initialization

// Select Page 1 (addr 0x00..0x7F)
static const EnvWrite_t txPage1 = {0x73, 0x10};
static SPI_Xfer_t Page1 = {&EnvSPI, TX, (void *)&txPage1, 2, 1};

// Select Page 0 (addr 0x80..0xFF)
static const EnvWrite_t txPage0 = {0x73, 0x00};
static SPI_Xfer_t Page0 = {&EnvSPI, TX, (void *)&txPage0, 2, 1};

// Reset sensor (datasheet 5.3.1.5 / Table 20)
static const EnvWrite_t txResetSensor = {0x60, 0xB6}; // Page 1
static SPI_Xfer_t ResetSensor = {&EnvSPI, TX, (void *)&txResetSensor, 2, 1};

// Read ID (datasheet 5.3.1.6 / Table 20)
static uint8_t rxId[1];
static const EnvWrite_t txIdAddr = {0x50 | READ}; // Page 1
static SPI_Xfer_t ReadId1 = {&EnvSPI, TX, (void *)&txIdAddr, 1, 0};
static SPI_Xfer_t ReadId2 = {&EnvSPI, RX, (void *)&rxId[0], 1, 1};

// Configure oversampling (temp & humidity)
static const EnvWrite_t txOvsp[2] = {
    {0x72, 0x01},
    {0x74, 0x40} //40 for 54
}; // Page 1
static SPI_Xfer_t SetOvsp = {&EnvSPI, TX, (void *)&txOvsp[0], 4, 1};

// Get Calibration Parameters (temperature)
// Datasheet Table 11

static uint16_t par_t[3];

static const EnvWrite_t txParTAddr1 = {0xE9 | READ}; // Page 0
static SPI_Xfer_t ParT1 = {&EnvSPI, TX, (void *)&txParTAddr1, 1, 0};
static SPI_Xfer_t ParT2 = {&EnvSPI, RX, (void *)&par_t[0], 2, 1};

static const EnvWrite_t txParTAddr2 = {0x8A | READ}; // Page 0
static SPI_Xfer_t ParT3 = {&EnvSPI, TX, (void *)&txParTAddr2, 1, 0};
static SPI_Xfer_t ParT4 = {&EnvSPI, RX, (void *)&par_t[1], 3, 1};

// Get Calibration Parameters (humidity)
// Datasheet Table 13

static uint16_t par_h[8];
static uint8_t rx_buffer_hum[9];

static const EnvWrite_t txParHAddr = {0xE1 | READ}; // Page 0
static SPI_Xfer_t ParH1 = {&EnvSPI, TX, (void *)&txParHAddr, 1, 0};
static SPI_Xfer_t ParH2 = {&EnvSPI, RX, (void *)&rx_buffer_hum[0], 9, 1};

void ProcessHumidityParameters(void) {
    // Byte 1 split (datasheet Table 13)
    par_h[0] = (rx_buffer_hum[2] << 4) | (rx_buffer_hum[1] & 0x0F);
    par_h[1] = (rx_buffer_hum[0] << 4) | ((rx_buffer_hum[1] & 0xF0) >> 4);

    // Remaining bytes 1:1
    for (uint8_t i = 0; i < 5; i++) {
        par_h[2 + i] = rx_buffer_hum[3 + i];
    }
}

// Measurement

// Trigger measurement (datasheet 3.2.1)
static const EnvWrite_t txTrigMeasAddr = {0x74, 0x41}; // Page 1
static SPI_Xfer_t TrigMeas = {&EnvSPI, TX, (void *)&txTrigMeasAddr, 2, 1};

// Check Status (datasheet 5.3.5.1)
static uint8_t status;
static const EnvWrite_t txStatusAddr = {0x1D | READ}; // Page 1
static SPI_Xfer_t Status1 = {&EnvSPI, TX, (void *)&txStatusAddr, 1, 0};
static SPI_Xfer_t Status2 = {&EnvSPI, RX, (void *)&status, 1, 1};

// Read Humidity (datasheet 5.3.4.3)
static uint8_t humidityData[2];
static const EnvWrite_t txHumAddr = {0x25 | READ}; // Page 1
static SPI_Xfer_t Hum1 = {&EnvSPI, TX, (void *)&txHumAddr, 1, 0};
static SPI_Xfer_t Hum2 = {&EnvSPI, RX, (void *)&humidityData, 2, 1};

// Read Temperature (datasheet 5.3.4.2)
static uint8_t tempData[3];
static const EnvWrite_t txTempAddr = {0x22 | READ}; // Page 1
static SPI_Xfer_t Temp1 = {&EnvSPI, TX, (void *)&txTempAddr, 1, 0};
static SPI_Xfer_t Temp2 = {&EnvSPI, RX, (void *)&tempData, 3, 1};

// Calculations and display

static double CalcTemperature(void) {
	uint32_t temp_adc;
	double var1, var2, t_fine, temp_comp;

	// temp_adc is 20-bit: MSB = tempData[0], LSB = tempData[1], XLSB[7:4] = tempData[2]
	temp_adc = ((uint32_t)tempData[0] << 12) |
	           ((uint32_t)tempData[1] << 4)  |
	           ((uint32_t)tempData[2] >> 4);

	// Extract calibration parameters from par_t[] buffer
	uint16_t par_t1_u = par_t[0];
	int16_t  par_t2_s = (int16_t)par_t[1];
	int8_t   par_t3_s = (int8_t)(((uint8_t *)par_t)[4]);	// third byte read

	double par_t1_d = (double)par_t1_u;
	double par_t2_d = (double)par_t2_s;
	double par_t3_d = (double)par_t3_s;

	// Refer to datasheet 3.3.1 and Table 11 (floating-point formula)
	var1 = (((double)temp_adc / 16384.0) - (par_t1_d / 1024.0)) * par_t2_d;
	var2 = ((((double)temp_adc / 131072.0) - (par_t1_d / 8192.0)) *
	        (((double)temp_adc / 131072.0) - (par_t1_d / 8192.0))) *
	       (par_t3_d * 16.0);
	t_fine = var1 + var2;
	temp_comp = t_fine / 5120.0;

	return temp_comp;	// °C
}

static double CalcHumidity(double temp_comp) {
	uint16_t hum_adc;
	double var1, var2, var3, var4, hum_comp;

	// hum_adc is 16-bit: MSB = humidityData[0], LSB = humidityData[1]
	hum_adc = ((uint16_t)humidityData[0] << 8) | humidityData[1];

	// Map calibration parameters
	double par_h1_d = (double)(int16_t)par_h[0];
	double par_h2_d = (double)(int16_t)par_h[1];
	double par_h3_d = (double)(int8_t)(par_h[2] & 0xFF);
	double par_h4_d = (double)(int8_t)(par_h[3] & 0xFF);
	double par_h5_d = (double)(int8_t)(par_h[4] & 0xFF);
	double par_h6_d = (double)(int8_t)(par_h[5] & 0xFF);
	double par_h7_d = (double)(int8_t)(par_h[6] & 0xFF);

	// Refer to datasheet 3.3.3 and Table 13 (floating-point formula)
	var1 = hum_adc - (par_h1_d * 16.0 + (par_h3_d / 2.0) * temp_comp);
	var2 = var1 * ((par_h2_d / 262144.0) *
	       (1.0 + (par_h4_d / 16384.0) * temp_comp +
	       (par_h5_d / 1048576.0) * temp_comp * temp_comp));
	var3 = par_h6_d / 16384.0;
	var4 = par_h7_d / 2097152.0;
	hum_comp = var2 + ((var3 + (var4 * temp_comp)) * var2 * var2);

	// Clamp to physical range 0–100 %
	if (hum_comp > 100.0)
		hum_comp = 100.0;
	else if (hum_comp < 0.0)
		hum_comp = 0.0;

	return hum_comp;	// %RH
}

static void ProcessEnvData (void) {
	double temperature;
	double humidity;

	temperature = CalcTemperature();
	humidity = CalcHumidity(temperature);

	// Display temperature and humidity to 1 decimal place
	DisplayPrint(CALC, 0, "Temp: %.1f C", temperature);
	DisplayPrint(CALC, 1, "Hum : %.1f %%", humidity);
}

// Initialization

void Init_Enviro(void) {

#if (__FPU_PRESENT == 1) && (__FPU_USED == 1)
    // Enable access to Floating Point Unit (FPU)
    SCB->CPACR |= 0b11 << 10 * 2 | 0b11 << 11 * 2;
#endif

    SPI_Enable(EnvSPI);

    // Initialize sensor
    SPI_Request(&Page0);
    SPI_Request(&ResetSensor);
    SPI_Request(&ReadId1);
    SPI_Request(&ReadId2);
    SPI_Request(&SetOvsp);

    state = WAIT_INIT;
}

// Task state machine

void Task_Enviro (void) {
	switch (state) {

	case WAIT_INIT:
		// Wait for initialization to complete
		if (!SetOvsp.busy) {
			printf("Read ID: %x\n", rxId[0]);
			if (rxId[0] != 0x61) {
				printf("ERROR: Read ID incorrect!\n");
			}
			state = GET_PARAMS;
		}
		break;

	case GET_PARAMS:
		// Get calibration parameters for temperature and humidity
		// Refer to SPI transfers above
		SPI_Request(&ParT1);
		SPI_Request(&ParT2);
		SPI_Request(&ParT3);
		SPI_Request(&ParT4);
		SPI_Request(&ParH1);
		SPI_Request(&ParH2);
		state = WAIT_PARAMS;
		break;

	case WAIT_PARAMS:
		// Wait for reads to complete
		if (!ParH2.busy) {
			// Temperature parameters saved in place
			// Humidity parameters require some processing
			ProcessHumidityParameters();
			state = TRIGGER_MEAS;
		}
		break;

	case TRIGGER_MEAS:
		// Trigger humidity and temperature measurement
		SPI_Request(&Page1);
		SPI_Request(&TrigMeas);
		SPI_Request(&Status1);
		SPI_Request(&Status2);
		state = WAIT_STATUS;
		break;

	case WAIT_STATUS:
		// Wait for status to show complete
		if (!Status2.busy) {
			if (status & 0x80) {
				// Read humidity and temperature
				// Refer to SPI transfers above
				SPI_Request(&Hum1);
				SPI_Request(&Hum2);
				SPI_Request(&Temp1);
				SPI_Request(&Temp2);
				state = MEAS_READY;
				break;
			} else {
				// Read status again
				SPI_Request(&Status1);
				SPI_Request(&Status2);
			}
		}
		break;

	case MEAS_READY:
		// Wait for reads to complete
		if (!Temp2.busy) {
			ProcessEnvData();	// Calculate temperature and humidity
			state = TRIGGER_MEAS;	// Start the next measurement
		}
		break;
	}
}
