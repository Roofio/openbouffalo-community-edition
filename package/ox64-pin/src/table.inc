/* Bit N set means function number N exists on that GPIO.
 * Function 7 (UART0/1/2) and function 11 (GPIO) are included for GPIO0-GPIO43.
 */
static const uint32_t supported[GPIO_COUNT] = {
	0x0cbf0cfb, /* GPIO0 */
	0x0cbf08fb, /* GPIO1 */
	0x0cbf08fb, /* GPIO2 */
	0x0cbf08fb, /* GPIO3 */
	0x0cbf0cfb, /* GPIO4 */
	0x0cbf0cfb, /* GPIO5 */
	0x0cbf0cea, /* GPIO6 */
	0x0cbf08ea, /* GPIO7 */
	0x0cbf08ea, /* GPIO8 */
	0x0cbf08ea, /* GPIO9 */
	0x0cbf08fa, /* GPIO10 */
	0x0cff0cea, /* GPIO11 */
	0x0dff0cea, /* GPIO12 */
	0x0dff0cea, /* GPIO13 */
	0x0cbf08ea, /* GPIO14 */
	0x0cbf08ea, /* GPIO15 */
	0x0dff0efa, /* GPIO16 */
	0x0dff0efa, /* GPIO17 */
	0x0dff0efa, /* GPIO18 */
	0x0dff0efa, /* GPIO19 */
	0x0dff0afa, /* GPIO20 */
	0x0dff0afa, /* GPIO21 */
	0x0dff0aea, /* GPIO22 */
	0x0dff0aea, /* GPIO23 */
	0x0dbf0bea, /* GPIO24 */
	0x0dbf0bfa, /* GPIO25 */
	0x0dbf0bfa, /* GPIO26 */
	0x0dbf0bfa, /* GPIO27 */
	0x0dbf0bea, /* GPIO28 */
	0x0dbf0bea, /* GPIO29 */
	0x0dbf0bea, /* GPIO30 */
	0x0dbf0bea, /* GPIO31 */
	0x0dbf0bea, /* GPIO32 */
	0x0dbf09ea, /* GPIO33 */
	0x0cbf0dfe, /* GPIO34 */
	0x0cbf09fe, /* GPIO35 */
	0x0cbf09fe, /* GPIO36 */
	0x0cbf09fe, /* GPIO37 */
	0x0cbf09fe, /* GPIO38 */
	0x0cbf08fe, /* GPIO39 */
	0x0cff0cea, /* GPIO40 */
	0x0cbf08ea, /* GPIO41 */
	0x0cbf08ea, /* GPIO42 */
	0x0cbf08ea, /* GPIO43 */
	0x00000000, /* GPIO44 */
	0x00000000, /* GPIO45 */
};

