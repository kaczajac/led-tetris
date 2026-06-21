/*========================================================*
  Project: Tetris on an LED display
  Date: 07.06.2026
  Authors: kaczajac, oxjvstyna
 *========================================================*/


#include <DMD_RGB.h>
#include <Keypad.h>
#include <Fonts/Picopixel.h>


/*-----------------------------*
 * DMD_STM32a library config
 *-----------------------------*/
 

#define DMD_PIN_A     6
#define DMD_PIN_B     7
#define DMD_PIN_C     8
#define DMD_PIN_D     9
#define DMD_PIN_E     10
#define DMD_PIN_nOE   15  
#define DMD_PIN_LAT   12
 
#define DMD_PIN_R0    0
#define DMD_PIN_G0    1
#define DMD_PIN_B0    2
#define DMD_PIN_R1    3
#define DMD_PIN_G1    4
#define DMD_PIN_B1    5
#define DMD_PIN_CLK   11

#define DISP_ACROSS     1
#define DISP_DOWN       1

#define DISP_RES_X    64    
#define DISP_RES_Y    32   

#define ENABLE_DUAL_BUFFER  true

 
static uint8_t mux_list[] = { DMD_PIN_A , DMD_PIN_B , DMD_PIN_C , DMD_PIN_D , DMD_PIN_E };
 
static uint8_t custom_rgbpins[] = { DMD_PIN_CLK, DMD_PIN_R0, DMD_PIN_G0, DMD_PIN_B0, DMD_PIN_R1, DMD_PIN_G1, DMD_PIN_B1 };

static DMD_RGB <RGB64x32plainS16, COLOR_4BITS> display(mux_list, DMD_PIN_nOE, DMD_PIN_LAT, custom_rgbpins, 
                                                       DISP_ACROSS, DISP_DOWN, ENABLE_DUAL_BUFFER);


/*-----------------------------*
 * Keypad library config
 *-----------------------------*/


#define KEYPAD_ROWS   2
#define KEYPAD_COLS   3


char keys[KEYPAD_ROWS][KEYPAD_COLS] = {
  {'0', '1', '2' },
  {'3', '4', '5' }
};

byte pin_rows[KEYPAD_ROWS] = { 19, 17 };
byte pin_cols[KEYPAD_COLS] = { 28, 16, 26 };

Keypad keypad = Keypad( makeKeymap(keys), pin_rows, pin_cols, KEYPAD_ROWS, KEYPAD_COLS );


/*-----------------------------*
 * Tetris main code
 *-----------------------------*/


// Tetrominoes scale - '2' means that a tetromino
// is built of 2x2 blocks


#define SCALE           2


// Border parameters - should stay fixed


#define BORDER_X        5
#define BORDER_Y        22

#define BORDER_WIDTH    20
#define BORDER_HEIGHT   40

#define BORDER_COLOR    display.Color888(50, 0, 255)


// Grid parameters (space inside the border) - should
// stay fixed


#define GRID_X        BORDER_X + 1
#define GRID_Y        BORDER_Y 

#define GRID_WIDTH    20
#define GRID_HEIGHT   40

#define GRID_ROWS     GRID_HEIGHT / SCALE
#define GRID_COLS     GRID_WIDTH / SCALE


// Global game context


typedef enum {
  STATE_PLAY,
  STATE_GAME_OVER
} GameState;


typedef struct {
  uint8_t   id;
  uint8_t   rotation_state;
  uint8_t   x;
  uint8_t   y;
} Block;


GameState state;
uint16_t grid[GRID_ROWS][GRID_COLS];
Block current;
Block next;
unsigned long update_interval;
unsigned long last_time;
uint8_t score;


// Grid and border logic helper functions


bool is_row_completed(uint8_t row) {

  for (uint8_t col = 0; col < GRID_COLS; col++) {
    if (grid[row][col] == 0) {
      return false;
    }
  }

  return true;

}


void clear_row(uint8_t row) {

  for (uint8_t col = 0; col < GRID_COLS; col++) {
    grid[row][col] = 0;
  }

}


void move_row_down(uint8_t row, uint8_t num_rows) {

  for (uint8_t col = 0; col < GRID_COLS; col++) {
    grid[row + num_rows][col] = grid[row][col];
    grid[row][col] = 0;
  }

}


uint8_t clear_completed_rows() {

  uint8_t completed = 0;

  for (uint8_t row = GRID_ROWS - 1; row > 0; row--) {

    if (is_row_completed(row)) {
      clear_row(row);
      completed += 1;
    } else if (completed > 0) {
      move_row_down(row, completed);
    }

  }

  return completed;

}


void grid_draw() {

  for (uint8_t row = 0; row < GRID_ROWS; row++) {
    for (uint8_t col = 0; col < GRID_COLS; col++) {

      uint16_t color = grid[row][col];
      uint8_t x = GRID_X + col * SCALE;
      uint8_t y = GRID_Y + row * SCALE;

      display.fillRect(x, y, SCALE, SCALE, color);     

    }
  }

}


void border_draw() {

  display.drawFastVLine(BORDER_X, BORDER_Y, 
                        BORDER_HEIGHT, BORDER_COLOR);

  display.drawFastVLine(BORDER_X + BORDER_WIDTH + 1, BORDER_Y, 
                        BORDER_HEIGHT, BORDER_COLOR);

  display.drawFastHLine(BORDER_X, BORDER_Y + BORDER_HEIGHT, 
                        BORDER_WIDTH + 2, BORDER_COLOR);

}


// Tetrominoes logic helper functions and constants


const uint8_t S[][4][2] = {
  {
    {0, 1},
    {0, 2},
    {1, 0},
    {1, 1}
  },
  {
    {0, 1},
    {1, 1},
    {1, 2},
    {2, 2}
  },
  {
    {1, 1},
    {1, 2},
    {2, 0},
    {2, 1}
  },
  {
    {0, 0},
    {1, 0},
    {1, 1},
    {2, 1}
  }
};


const uint8_t Z[][4][2] = {
  {
    {0, 0},
    {0, 1},
    {1, 1},
    {1, 2}
  },
  {
    {0, 2},
    {1, 2},
    {1, 1},
    {2, 1}
  },
  {
    {1, 0},
    {1, 1},
    {2, 1},
    {2, 2}
  },
  {
    {0, 1},
    {1, 0},
    {1, 1},
    {2, 0}
  }
};


const uint8_t I[][4][2] = {
  {
    {1, 0},
    {1, 1},
    {1, 2},
    {1, 3}
  },
  {
    {0, 2},
    {1, 2},
    {2, 2},
    {3, 2}
  },
  {
    {2, 0},
    {2, 1},
    {2, 2},
    {2, 3}
  },
  {
    {0, 1},
    {1, 1},
    {2, 1},
    {3, 1}
  }
};


const uint8_t O[][4][2] = {
  {
    {0, 0},
    {0, 1},
    {1, 0},
    {1, 1}
  }
};


const uint8_t J[][4][2] = {
  {
    {0, 0},
    {1, 0},
    {1, 1},
    {1, 2}
  },
  {
    {0, 1},
    {0, 2},
    {1, 1},
    {2, 1}
  },
  {
    {1, 0},
    {1, 1},
    {1, 2},
    {2, 2}
  },
  {
    {0, 1},
    {1, 1},
    {2, 0},
    {2, 1}
  }
};


const uint8_t L[][4][2] = {
  {
    {0, 2},
    {1, 0},
    {1, 1},
    {1, 2}
  },
  {
    {0, 1},
    {1, 1},
    {2, 1},
    {2, 2}
  },
  {
    {1, 0},
    {1, 1},
    {1, 2},
    {2, 0}
  },
  {
    {0, 0},
    {0, 1},
    {1, 1},
    {2, 1}
  }
};


const uint8_t T[][4][2] = {
  {
    {0, 1},
    {1, 0},
    {1, 1},
    {1, 2}
  },
  {
    {0, 1},
    {1, 1},
    {1, 2},
    {2, 1}
  },
  {
    {1, 0},
    {1, 1},
    {1, 2},
    {2, 1}
  },
  {
    {0, 1},
    {1, 0},
    {1, 1},
    {2, 1}
  }
};


const uint8_t (*block_shape[])[4][2] = {
  S, Z, I, O, J, L, T
};


const uint16_t block_color[] = {
  display.Color888(0, 255, 0),
  display.Color888(255, 0, 0),
  display.Color888(0, 255, 255),
  display.Color888(255, 255, 0),
  display.Color888(255, 70, 0),
  display.Color888(0, 0, 255),
  display.Color888(150, 0, 150)
};


const uint8_t block_max_rotations[] = {
  4, 4, 4, 1, 4, 4, 4
};


bool block_is_inside(Block *block) {

  for (uint8_t pair = 0; pair < 4; pair++) {
    uint8_t x = block->x + block_shape[block->id][block->rotation_state][pair][0];
    uint8_t y = block->y + block_shape[block->id][block->rotation_state][pair][1];
    if (x < 0 || x >= GRID_COLS || y < 0 || y >= GRID_ROWS) {
      return false;
    }
  }

  return true;

}


bool block_fits(Block *block) {

  for (uint8_t pair = 0; pair < 4; pair++) {
    uint8_t x = block->x + block_shape[block->id][block->rotation_state][pair][0];
    uint8_t y = block->y + block_shape[block->id][block->rotation_state][pair][1];
    if (grid[y][x] != 0) {
      return false;
    }
  }

  return true;

}


void block_draw(Block *block) {

  for (uint8_t pair = 0; pair < 4; pair++) {
    uint8_t x = block->x + block_shape[block->id][block->rotation_state][pair][0];
    uint8_t y = block->y + block_shape[block->id][block->rotation_state][pair][1];
    display.fillRect(GRID_X + x * SCALE, GRID_Y + y * SCALE, 
                     SCALE, SCALE, block_color[block->id]);
  }

}


void block_lock(Block *block) {
  
  for (uint8_t pair = 0; pair < 4; pair++) {
    uint8_t x = block->x + block_shape[block->id][block->rotation_state][pair][0];
    uint8_t y = block->y + block_shape[block->id][block->rotation_state][pair][1];
    grid[y][x] = block_color[block->id];
  }

  current = next;
  block_init_random(&next);
  score += clear_completed_rows();

  if (!block_fits(block)) {
    state = STATE_GAME_OVER;
  }

}


void block_move(Block *block, uint8_t x, uint8_t y) {

  block->x += x;
  block->y += y;
  
  if (!block_is_inside(block) || !block_fits(block)) {
    block->x -= x;
    block->y -= y;
    if (y == 1) { // Moving down
      block_lock(block);
    }
  }

}


void block_rotate(Block *block) {

  block->rotation_state++;
  block->rotation_state %= block_max_rotations[block->id];

  if (!block_is_inside(block)) {
    block->rotation_state--;
    if (block->rotation_state < 0) {
      block->rotation_state = block_max_rotations[block->id] - 1;
    }
  }

}


void block_init_random(Block *block) {

  block->id = random(0, 7);
  block->rotation_state = 0;
  block->x = 4;
  block->y = 0;

}


// Uncategorized helper functions


void handle_key_input(char key) {

  switch (key) {
    case '1': { // Rotation
      block_rotate(&current);
    } break;

    case '3': { // Left
      block_move(&current, -1, 0);
    } break;

    case '4': { // Down
      block_move(&current, 0, 1);
    } break;

    case '5': { // Right
      block_move(&current, 1, 0);
    } break;
    
    default:
      break;
  }

}


void update_scoreboard() {
  
  display.fillRect(0, 0, DISP_RES_Y, 20, 0);
  display.setCursor(1, 5);
  display.printf("SCORE %02d", score);

  display.setCursor(1, 15);
  display.printf("NEXT");

  for (uint8_t pair = 0; pair < 4; pair++) {
    uint8_t x = block_shape[next.id][1][pair][0];
    uint8_t y = block_shape[next.id][1][pair][1];
    display.fillRect(22 + x * SCALE, 9 + y * SCALE, 
                     SCALE, SCALE, block_color[next.id]);
  }

}


// Game setup and loop


void setup() {

  randomSeed(micros());

  // Game context

  state = STATE_PLAY;

  block_init_random(&current);
  block_init_random(&next);

  update_interval = 300;
  last_time = 0;
  score = 0;

  // Display

  display.init();
  display.fillScreen(0);
  display.setBrightness(25);
  display.setRotation(3);       // Bottom display orientation
  display.setFont(&Picopixel);

  border_draw();
  
  delay(500);                  

}


void loop() {

  switch (state) {

    case STATE_PLAY: {
     
      // Handling player input
      
      char key = keypad.getKey();
      if (key) {
        handle_key_input(key);
      }

      // Handling tetrominoes falling over time 

      unsigned long now = millis();
      if (now - last_time >= update_interval) {
        last_time = now;
        block_move(&current, 0, 1);
        update_scoreboard();
      }

      // Rendering UI
      
      grid_draw();
      block_draw(&current);

    } break;

    case STATE_GAME_OVER: {

      // Render "Game Over" screen with 
      // the player's score

      display.fillScreen(0);
      display.setCursor(7, 25);
      display.printf("Game");
      display.setCursor(7, 32);
      display.printf("Over!");
      display.setCursor(1, 42);
      display.printf("SCORE %02d", score);
      
      char key = keypad.getKey();
      if (key) {

        // Restart the game
        
        display.fillScreen(0);

        border_draw();

        state = STATE_PLAY;
        block_init_random(&current);
        block_init_random(&next);
        score = 0;

        update_scoreboard();

        for (uint8_t row = 0; row < GRID_ROWS; row++) {
          for (uint8_t col = 0; col < GRID_COLS; col++) {
            grid[row][col] = 0;
          }
        }

      }
    } break;

  }

  // Make sure to swap back and front buffers
  // to see rendering!

  display.swapBuffers(true);
  
}
