#include <unistd.h>
#include <stdio.h>

/*Project-Tron Game on DE10-LITE FPGA (embedded C and VGA hardware control with Interrupt Servie Routine(ISR)

Description:I implemented a Tron style game in C on a FPGA DE10-LITE. This project uses the idea of Interrupt Service Routine to make the game react to inputs more 
efficiently. The project uses a VGA display, memory mapped registers, hardware timer delays, push buttons for player input to control player vs computer(AI) algorithm.
The game tracks collisions, game win logic, point increment logic, and displays the score on the hex. Using pixel lookahead player movement can be mapped. This project
introduced me to the world of embedded C and the endless possibilities that come with it. It sharpened and deepened my understanding of hardware registers
embedded programming and real time control on FPGA designs. 

After learning about embedded C I have grew more passionate about electrical engineering in this sub field of embedded programming, I also have some other 
projects in system verilog like a simple CPU implementation, I just dont have a portfolio projects, if you took time to open this file and read this I really appreciate you
as well as the genuine opportunity. If you have any quesiton please feel free to email me at waynex1g@gmail.com
*/



// if using CPUlator, you should copy+paste contents of the file below instead of using #include
/*******************************************************************************
 * This file provides address values that exist in the DE10-Lite Computer
 * This file also works for DE1-SoC, except change #define DE10LITE to 0
 ******************************************************************************/

#ifndef __SYSTEM_INFO__
#define __SYSTEM_INFO__

#define DE10LITE 0 // change to 0 for CPUlator or DE1-SoC, 1 for DE10-Lite

 /* do not change anything after this line */

#if DE10LITE
#define BOARD				"DE10-Lite"
#define MAX_X		160
#define MAX_Y		120
#define YSHIFT		  8
#else
#define MAX_X		320
#define MAX_Y		240
#define YSHIFT		  9
#endif


/* Memory */
#define SDRAM_BASE			0x00000000
#define SDRAM_END			0x03FFFFFF
#define FPGA_PIXEL_BUF_BASE		0x08000000
#define FPGA_PIXEL_BUF_END		0x0800FFFF
#define FPGA_CHAR_BASE			0x09000000
#define FPGA_CHAR_END			0x09001FFF

/* Devices */
#define LED_BASE			0xFF200000
#define LEDR_BASE			0xFF200000
#define HEX3_HEX0_BASE			0xFF200020
#define HEX5_HEX4_BASE			0xFF200030
#define SW_BASE				0xFF200040
#define KEY_BASE			0xFF200050
#define JP1_BASE			0xFF200060
#define ARDUINO_GPIO			0xFF200100
#define ARDUINO_RESET_N			0xFF200110
#define JTAG_UART_BASE			0xFF201000
#define TIMER_BASE			0xFF202000
#define TIMER_2_BASE			0xFF202020
#define MTIMER_BASE			0xFF202100
#define RGB_RESAMPLER_BASE    		0xFF203010
#define PIXEL_BUF_CTRL_BASE		0xFF203020
#define CHAR_BUF_CTRL_BASE		0xFF203030
#define ADC_BASE			0xFF204000
#define ACCELEROMETER_BASE		0xFF204020

#define UP 90
#define LEFT 180
#define DOWN 270
#define RIGHT 0

/* Nios V memory-mapped registers */
#define MTIME_BASE             		0xFF202100
#define CLOCK_RATE 10000000
#endif


typedef uint16_t pixel_t;

typedef struct {
	pixel_t colour;
	int alive;
	int xposition;
	int yposition;
	int direction;
	int score;
}player;

volatile pixel_t* pVGA = (pixel_t*)FPGA_PIXEL_BUF_BASE;
volatile int* KEY_PTR = (int*)KEY_BASE;
volatile int* key_HEX3_HEX0 = (int*)HEX3_HEX0_BASE;
volatile int* SW_PTR = (int *)SW_BASE;
volatile uint32_t *mtime_ptr = (uint32_t *) MTIMER_BASE;
const uint64_t PERIOD = (uint64_t)CLOCK_RATE;

//-----------FUNCTION PROTOTYPES-----------//
void setup();
void win(player* p);
void find_direction(player* p);
void move_player(player* p);
int scan_key0();
int scan_key1();
pixel_t readpixel(int y, int x);
void finddirectionrobot(player* p);
void restart_match(player* human, player* robot);
void AI_DIRECTION_UNIT(player* robot);
void AI_LOGIC_FORWARD(player* robot);
void AI_LOGIC_LEFT(player* robot);
void AI_LOGIC_RIGHT(player* robot);
int checkwinner(player* human, player* robot);
void get_hex(player* human, player* robot);
uint64_t get_mtimer(volatile uint32_t *time_ptr);
/*
void setup_mtimecmp();
void mtimer_ISR(void);
static void handler(void) __attribute__ ((interrupt ("machine")));
void setup_cpu_irqs(uint32_t new_mie_value);
void set_mtimer(volatile uint32_t* time_ptr, uint64_t new_time64);

*/
uint64_t parse_sw(uint64_t tickspeed);


const pixel_t blk = 0x0000;
const pixel_t wht = 0xffff;
const pixel_t red = 0xf800;
const pixel_t grn = 0x07e0;
const pixel_t blu = 0x001f;

//void delay(int N)
//{
//	for (int i = 0; i < N; i++)
//		*pVGA; // read volatile memory location to waste time
//}




//---------------------Lab 10---------------------//


//STEP 2 DELAY//
void delay(uint64_t period){
	uint64_t startTime = get_mtimer(mtime_ptr);

	while(get_mtimer(mtime_ptr) - startTime < period){
		//do sum
	}
}

void set_mtimer(volatile uint32_t* time_ptr, uint64_t new_time64){
	*(time_ptr + 0) = (uint32_t)0;
	//set time_ptr low to zero 
	*(time_ptr + 1) = (uint32_t)(new_time64 >> 32);
	//set hi part
	*(time_ptr + 0) = (uint32_t)new_time64;
	//set low part
}

uint64_t get_mtimer(volatile uint32_t *time_ptr){
	uint32_t mtime_h, mtime_l;

	do{
		mtime_h = *(time_ptr + 1);
		mtime_l = *(time_ptr + 0);
	}while(mtime_h != *(time_ptr + 1));

	return ((uint64_t)mtime_h << 32) | mtime_l;
}



void setup_mtimecmp(){
	uint64_t mtime64 = get_mtimer(mtime_ptr);
	//read current mtime

	mtime64 = (mtime64/PERIOD+1) * PERIOD;
	//compute end of next time PERIOD

	set_mtimer(mtime_ptr + 2, mtime64);
	//write first mytimecmp("+2" == mtimecmp)
}



void mtimer_ISR(void){
	uint64_t mtimecmp64 = get_mtimer(mtime_ptr + 2);

	mtimecmp64 += PERIOD;

	set_mtimer(mtime_ptr+2, mtimecmp64);

	//do some shit
	printf("Haha");
}

void handler(void){
	int mcause_value;

	__asm__ volatile("csrr %0, mcause" : "=r"(mcause_value));

	if(mcause_value == 0x80000007){
		mtimer_ISR();
	}
}

void setup_cpu_irqs(uint32_t new_mie_value){
	uint32_t mstatus_value, mtvec_value, old_mie_value;

	mstatus_value = 0b1000;
	mtvec_value = (uint32_t *) &handler;

	__asm__ volatile("csrc mstatus, %0" :: "r"(mstatus_value));
	//mater irq disable

	__asm__ volatile("csrw mtvec, %0" :: "r"(mtvec_value));
	//sets handler

	__asm__ volatile("csrr %0, mie" : "=r"(old_mie_value));
	__asm__ volatile("csrc mie, %0" :: "r"(old_mie_value));
	__asm__ volatile("csrs mie, %0" ::"r"(new_mie_value));

	__asm__ volatile ("csrs mstatus, %0" :: "r"(mstatus_value));

}


/* STARTER CODE BELOW. FEEL FREE TO DELETE IT AND START OVER */


void drawPixel(int y, int x, pixel_t colour)
{
	*(pVGA + (y << YSHIFT) + x) = colour;
}

pixel_t makePixel(uint8_t r8, uint8_t g8, uint8_t b8)
{
	// inputs: 8b of each: red, green, blue
	const uint16_t r5 = (r8 & 0xf8) >> 3; // keep 5b red
	const uint16_t g6 = (g8 & 0xfc) >> 2; // keep 6b green
	const uint16_t b5 = (b8 & 0xf8) >> 3; // keep 5b blue
	return (pixel_t)((r5 << 11) | (g6 << 5) | b5);
}

void rect(int y1, int y2, int x1, int x2, pixel_t c)
{
	for (int y = y1; y < y2; y++)
		for (int x = x1; x < x2; x++)
			drawPixel(y, x, c);
}

//------------------SETUP-------------------//
void setup() {
	const int half_y = MAX_Y / 2;
	const int half_x = MAX_X / 2;
	//black out
	rect(0, MAX_Y, 0, MAX_X, blk);
	//left border
	rect(0, MAX_Y, 0, 5, wht);
	//right border
	rect(0, MAX_Y, MAX_X - 5, MAX_X, wht);
	//top border
	rect(0, 5, 0, MAX_X, wht);
	//bottom border
	rect(MAX_Y - 5, MAX_Y, 0, MAX_X, wht);
	
	//OBSTACLES
	rect(half_y-50, half_y-30, half_x-10, half_x+10, wht);
	rect(half_y-10, half_y+10, half_x-10, half_x+10, grn);
	rect(half_y+30, half_y+50, half_x-10, half_x+10, wht);
}



//----------------PLAYER LOGIC----------------//
void find_direction(player* p) {
	int parsedkey;

	if (scan_key0()) {
		parsedkey = 1;
	}
	else if (scan_key1()) {
		parsedkey = 0;
	}
	else {
		parsedkey = 2;
	}
	
	
	if (parsedkey == 0) {//left
		p->direction = p->direction + 90;
	}
	if (parsedkey == 1) {//right
		p->direction = p->direction - 90;
	}
	if (p->direction == 360) {
		p->direction = 0;
	}
	if (p->direction == -90) {
		p->direction = 270;
	}
}

//AI-LOGIC//
void AI_DIRECTION_UNIT(player* robot) {
	AI_LOGIC_FORWARD(robot);
}

void AI_LOGIC_FORWARD(player* robot) {
	//LOOK ONE AND TWO PIXELS AHEAD
	int xadd, yadd;

	if (robot->direction == LEFT) {
		xadd = -1;
		yadd = 0;
	}
	if (robot->direction == RIGHT) {
		xadd = 1;
		yadd = 0;
	}
	if (robot->direction == UP) {
		xadd = 0;
		yadd = -1;
	}
	if (robot->direction == DOWN) {
		xadd = 0;
		yadd = 1;
	}
	//if either one is not black then AI turns left
	pixel_t one_pixel_ahead = readpixel(robot->yposition + yadd, robot->xposition + xadd);
	pixel_t two_pixel_ahead = readpixel(robot->yposition + 2 * yadd, robot->xposition + 2 * xadd);

	if (one_pixel_ahead != blk || two_pixel_ahead != blk) {
		//call left logic
		AI_LOGIC_LEFT(robot);
	}
	//it is black move forward 
	else {
		move_player(robot);
	}

}

void AI_LOGIC_LEFT(player* robot) {
	int xadd, yadd;

	if (robot->direction == LEFT) {
		xadd = 0;
		yadd = 1;
	}
	if (robot->direction == RIGHT) {
		xadd = 0;
		yadd = -1;
	}
	if (robot->direction == UP) {
		xadd = -1;
		yadd = 0;
	}
	if (robot->direction == DOWN) {
		xadd = 1;
		yadd = 0;
	}
	
	pixel_t one_pixel_left = readpixel(robot->yposition + yadd, robot->xposition + xadd);
	pixel_t two_pixel_left = readpixel(robot->yposition + 2*yadd, robot->xposition + 2*xadd);

	if (one_pixel_left != blk || two_pixel_left != blk) {
		AI_LOGIC_RIGHT(robot);
	}
	//otherwise its good and we move left
	else {
		robot->direction = robot->direction + 90;
		//move left
		
		if (robot->direction == 360) {
			robot->direction = 0;
		}
		if (robot->direction == -90) {
			robot->direction = 270;
		}
		//check if robot is out of bounds
		
		move_player(robot);
	}
}

void AI_LOGIC_RIGHT(player* robot) {
	int xadd, yadd;

	if (robot->direction == LEFT) {
		xadd = 0;
		yadd = -1;
	}
	if (robot->direction == RIGHT) {
		xadd = 0;
		yadd = 1;
	}
	if (robot->direction == UP) {
		xadd = 1;
		yadd = 0;
	}
	if (robot->direction == DOWN) {
		xadd = -1;
		yadd = 0;
	}

	pixel_t one_pixel_right = readpixel(robot->yposition + yadd, robot->xposition + xadd);
	pixel_t two_pixel_left = readpixel(robot->yposition + 2*yadd, robot->xposition + 2*xadd);
	
	if (one_pixel_right != blk || two_pixel_left != blk) {
		move_player(robot); //move the robot forward anyways
	}
	
	else { //both are black on right so we can move that way
		robot->direction = robot->direction - 90;
		
		if (robot->direction == 360) {
			robot->direction = 0;
		}
		
		if (robot->direction == -90) {
			robot->direction = 270;
		}
		
		move_player(robot);
	}
}



//MOVE PLAYER LOGIC//
//good//
void move_player(player* p) {
	if (p->direction == UP) {
		p->yposition = p->yposition - 1;
	}
	else if (p->direction == DOWN) {
		p->yposition = p->yposition + 1;
	}
	else if (p->direction == LEFT) {
		p->xposition = p->xposition - 1;
	}

	else if (p->direction == RIGHT) {
		p->xposition = p->xposition + 1;
	}
}

//Scans the input KEY 0//
//Good//
int scan_key0() {
	int key_value = *KEY_PTR;

	if ((key_value & 0x1) == 0x1) {
		return 1;
	}
	else {
		return 0;
	}
}

//Scans the input KEY 1//
//Good//
int scan_key1() {
	int key_value = *KEY_PTR;

	if ((key_value & 0x2) == 0x2) {
		return 1;
	}
	else {
		return 0;
	}
}


//--------------DEATH LOGIC------------------//
void death(player* p) {
	pixel_t next_pixel = readpixel(p->yposition, p->xposition);
	if (next_pixel != blk) {
		p->alive = 0;
	}
}

//HAD TO CHAT READ PIXEL AHEAD//
pixel_t readpixel(int y, int x) {
	return *(pVGA + (y << YSHIFT) + x);
}
//--------------DEATH LOGIC--------------//

//RESET THE GAME ONCE SOMEONE DIES//
void restart_match(player* human, player* robot) {
	const int half_y = MAX_Y / 2;
	const int half_x = MAX_X / 2;

	if (human->alive == 0 || robot->alive == 0) {
		
		if(human->alive == 1){
			human->score = human->score + 1;	
		}
		
		if(robot->alive == 1){
			robot->score = robot->score + 1;	
		}
		
		//RESET PLAYERS
		human->colour = red;
		human->alive = 1;
		human->xposition = MAX_X / 3;
		human->yposition = half_y;
		human->direction = RIGHT;

		robot->colour = blu;
		robot->alive = 1;
		robot->xposition = MAX_X - MAX_X/3;
		robot->yposition = half_y;
		robot->direction = LEFT;
		
		setup();
	}
}

int checkwinner(player* human, player* robot){
	
	if(human->score == 9){
		win(human);
		return 0;
	}
	if(robot->score == 9){
		win(robot);
		return 0;
	}
	return 1;
}


void win(player* p) {
	pixel_t win_color = p->colour;
	rect(0, MAX_Y, 0, MAX_X, win_color);
}

int parse_score(int score){
	
	if(score == 0){
		return 0b00000000;	
	}
	
	else if(score == 1){
		return 0b00000110;	
	}
	
	else if(score == 2){
		return 0b01011011;	
	}
	
	else if(score == 3){
		return 0b01001111;	
	}
	
	else if(score == 4){
		return 0b01100110;	
	}
	
	else if(score == 5){
		return 0b01101101;	
	}
	else if(score == 6){
		return 0b01111101;	
	}
	else if(score == 7){
		return 0b00000111;	
	}
	else if (score == 8){
		return 0b01111111;	
	}
	else {
		return 0b01100111;	
	}
	
}

void get_hex(player* human, player* robot){
	int robot_score = parse_score(robot->score);
	int human_score = parse_score(human->score);
	
	//ROBOT SCORE = HEX1 
	//HUMAN SCORE = HEX0
	* key_HEX3_HEX0 = (robot_score<<8) | human_score;
}

uint64_t parse_sw(uint64_t tickspeed){
	int sw_value = *SW_PTR;

	if((sw_value & 0x1) == 0x1){
		tickspeed = tickspeed + 1000000;
		return tickspeed;
	}
	else if((sw_value & 0x2) == 0x2){
		tickspeed = tickspeed + 2000000;
		return tickspeed;
	}
	else if((sw_value & 0x4) == 0x4){
		tickspeed = tickspeed + 3000000;
		return tickspeed;
	}
	else if((sw_value & 0x8) == 0x8){
		tickspeed = tickspeed + 4000000;
		return tickspeed;
	}
	else if((sw_value & 0x10) == 0x10){
		tickspeed = tickspeed + 5000000;
		return tickspeed;
	}
	else if((sw_value & 0x20) == 0x20){
		tickspeed = tickspeed + 6000000;
		return tickspeed;
	}
	else if ((sw_value & 0x40) == 0x40){
		tickspeed = tickspeed + 7000000;
		return tickspeed;
	}
	else if((sw_value & 0x80) == 0x80){
		tickspeed = tickspeed + 8000000;
		return tickspeed;
	}
	else if((sw_value & 0x100) == 0x100){
		tickspeed = tickspeed + 9000000;
		return tickspeed;
	}
	else if((sw_value & 0x200) == 0x200){
		tickspeed = tickspeed + 10000000;
		return tickspeed;
	}
	else{
		tickspeed = PERIOD;
		return tickspeed;
	}
}

int main()
{
	pixel_t colour;
	const int half_y = MAX_Y / 2;
	const int half_x = MAX_X / 2;
	printf("start\n");

	uint64_t tickspeed = PERIOD;

	int gamerunning = 1;
	//if game is running = 1



	player human = {
		.colour = red,
		.alive = 1,
		.xposition = MAX_X / 3,
		.yposition = half_y,
		.score = 0
	};

	player robot = {
		.colour = blu,
		.alive = 1,
		.xposition = 2 * MAX_X / 3,
		.yposition = half_y,
		.score = 0,
		.direction = LEFT
	};
	

	set_mtimer(mtime_ptr, (uint64_t)0);
	setup_mtimecmp();
	setup_cpu_irqs(1<<7);


	//GAME RUN LOGIC//
	while (gamerunning) {
		tickspeed = parse_sw(tickspeed);
		delay(tickspeed);

		//-----------HUMAN LOGIC----------//
		//FIND NEXT DIRECTION BASED ON KEY AND MOVE PLAYER//
		find_direction(&human);
		move_player(&human);
		//IMMEDIATLY CHECK DEATH UPON MOVE
		death(&human);
		//-----------HUMAN LOGIC----------//




		//----------ROBOT LOGIC-------------//
		
		AI_DIRECTION_UNIT(&robot);
		
		death(&robot);
		//----------ROBOT LOGIC-------------//
		//WAS DYING BECUASE I WASNT MOVING

		if ((human.xposition == robot.xposition && human.yposition == robot.yposition)) {
			robot.alive = 0;
			human.alive = 0;
		}

		if(robot.alive == 0 || human.alive == 0){
			restart_match(&human, &robot);
		}

		
		drawPixel(human.yposition, human.xposition, human.colour);//leave behind a trail
		drawPixel(robot.yposition, robot.xposition, robot.colour); //leave a trail beind robot
		
		gamerunning = checkwinner(&human, &robot);
		get_hex(&human, &robot);
	}
	










	//rect( 0, MAX_Y, 0, MAX_X, blk );
	//for( int y=0; y<half_y; y++ ) {
		//for( int x=0; x<half_x; x++ ) {
			// red, green, blue and white colour bars
			//const uint32_t scale = 256 * x / half_x; // scale = 0..255
			//colour = makePixel(     0,     0, scale ); drawPixel( y       , x       , colour );
			//colour = makePixel(     0, scale,     0 ); drawPixel( y       , x+half_x, colour );
			//colour = makePixel( scale,     0,     0 ); drawPixel( y+half_y, x       , colour );
			//colour = makePixel( scale, scale, scale ); drawPixel( y+half_y, x+half_x, colour );
			//delay(10000);
		//}
	//}
	printf("done\n");
}
