/* Quantization parameters */
#ifndef QUANTIZATION_PARAMS_H
#define QUANTIZATION_PARAMS_H

/* Input quantization */
#define INPUT_SCALE 0.03775075450539589f
#define INPUT_ZERO_POINT 12

/* Output quantization */
#define OUTPUT_SCALE 0.00390625f
#define OUTPUT_ZERO_POINT -128

/* Quantization helper macros */
#define QUANTIZE_INPUT(x) ((int8_t)((x) / INPUT_SCALE + INPUT_ZERO_POINT))
#define DEQUANTIZE_OUTPUT(x) (((float)(x) - OUTPUT_ZERO_POINT) * OUTPUT_SCALE)

#endif /* QUANTIZATION_PARAMS_H */

