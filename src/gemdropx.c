
/*
  gemdropx.c
  
  Gem Drop for X Window
  
  v.0.6
  
  based directly on GEMDROP.ACT, the original Atari 8-bit version of Gem Drop
  
  by Bill Kendrick
  gemdropx@newbreedsoftware.com
  http://www.newbreedsoftware.com/gemdropx/
  
  Atari version: August 17, 1997 - Sept. 24, 1997
  X Window version: November 5, 1997 - November 21, 1997
  X Window update: July 29, 1998 - April 4, 1999
  SDL mixer fixes: October 31, 1999
*/


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <math.h>
#include <sys/types.h>
#include <sys/time.h>
#include <unistd.h>
#ifdef JOY_YES
#define JOYSTICK
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/joystick.h>
#endif
#ifdef SOUND_YES
#define SOUND
#include <SDL/SDL.h>
#include <SDL/mixer.h>
#endif
#include "connect.h"
#include "window.h"
#include "hints.h"
#include "gc.h"
#include "color.h"
#include "visual.h"
#include "randnum.h"


/* Misc. value defines: */

#define NO 0
#define YES 1


/* Game stuff: */

#define FRAMERATE 50000
#define HEIGHT 11
#define WIDTH 10
#define NUM_EXPLOSIONS 100
#define STICKWAIT 2


/* Explosion type: */

typedef struct explosion_type {
  int exist;     /* do I exist? */
  int x, y;      /* position */
  int anim;      /* animation frame counter */
  int animrate;  /* pause for animation */
} explosion_type;


/* Object specifications: */

#define NUM_NORMAL_BLOCKS 4
#define NUM_ALL_BLOCKS 8
#define BOMB NUM_ALL_BLOCKS + 1
#define CLOCK NUM_ALL_BLOCKS + 2
#define WILDCARD NUM_ALL_BLOCKS + 3
#define NUM_SPECIALS 3
#define NUM_EXPLOSION_GFX 4
#define EXPLOSION_SLOW_VAL 1
#define HAPPY_GFX NUM_ALL_BLOCKS + NUM_SPECIALS + NUM_EXPLOSION_GFX + 1
#define SAD_GFX HAPPY_GFX + 1
#define WIN1_GFX SAD_GFX + 1
#define WIN2_GFX WIN1_GFX + 1
#define PATIENCE_GFX WIN2_GFX + 1
#define WARNING_GFX PATIENCE_GFX + 1
#define BRICK_GFX WARNING_GFX + 4
#define TITLE_GFX BRICK_GFX + 1
#define CREDITS_GFX TITLE_GFX + 1
#define LEVEL_GFX CREDITS_GFX + 1
#define LINES_GFX LEVEL_GFX + 1
#define NEED_GFX LINES_GFX + 1
#define NUMBERS_GFX NEED_GFX + 1
#define PAUSED_GFX NUMBERS_GFX + 1
#define SCORE_GFX PAUSED_GFX + 1
#define AUTHOR_GFX SCORE_GFX + 1
#define UHOH_GFX AUTHOR_GFX + 1
#define CONGRATULATIONS_GFX UHOH_GFX + 1
#define NUM_OBJECTS CONGRATULATIONS_GFX


/* Object (graphics) filenames: */

char * object_filenames[NUM_OBJECTS] = {"block", "yellowgem",
					"diamond", "disc",
					"dot", "bluegem", "fuji", "triangle",
					"bomb", "stopwatch", "wildcard",
					"explode0", "explode1",
					"explode2", "explode3",
					"happy", "sad", "win1", "win2",
					"patience", "warning1", "warning2",
					"warning3", "warning4", "brick",
					"title", "credits", "level", "lines",
					"need", "numbers", "paused", "score",
					"author", "uhoh", "congratulations"};


/* Sounds: */

enum {
  SND_BEGIN,
  SND_BOMB,
  SND_CLOCK,
  SND_GAMEOVER,
  SND_GOT,
  SND_LEVELSELECT,
  SND_WILDCARD,
  SND_WIN,
  SND_GRAB,
  SND_THROW,
  SND_BUZZER,
  SND_APPLAUSE,
  NUM_SOUNDS
};

/* Sound filenames: */

char * sound_filenames[NUM_SOUNDS] = {
  "begin", "bomb", "clock", "gameover", "got", "levelselect",
  "wildcard", "win", "grab", "throw", "buzzer", "applause"
};

enum {
  MOD_TITLE,
  MOD_GAME1,
  MOD_GAME2,
  MOD_GAME3,
  NUM_MODS
};

#define NUM_GAME_MODS 3

char * music_filenames[NUM_MODS] = {
  "hr_suds.xm", "22drops.mod", "citron.mod", "2force.xm"
};

#ifdef SOUND
Mix_Chunk * samples[NUM_SOUNDS];
Mix_Music * songs[NUM_MODS];
#endif


/* Cursors: */

enum {
  CURSOR_NOTHING,
  CURSOR_LEFT,
  CURSOR_RIGHT,
  CURSOR_ACTION,
  NUM_CURSORS
};

char * cursor_filenames[NUM_CURSORS] = {
  "nothing", "left", "right", "action"
};


/* Color palette values: */

#define COLOR_DIVIDE 18
#define MAX_COLORS 256


/* Globals: */

explosion_type explosions[NUM_EXPLOSIONS];
int blocks[HEIGHT][WIDTH], killsx[100], killsy[100];
int scorevals[15];
int level, gameover, frozen, carrying, howmany, leveldone, warning,
  whichexplosion, lines, firstround, linesneeded, happy, score, playerx,
  use_sound, max_level, clicks, no_music, game_playing;
#ifdef JOYSTICK
int js_fd;
struct JS_DATA_TYPE js;
#endif


/* X Window stuff: */

typedef struct _color_type {
  unsigned int red;
  unsigned int green;
  unsigned int blue;
  unsigned long pixel;
  int owner;
} color_type;


Colormap colormap;
int num_seen_colors;
color_type color_list[MAX_COLORS];
Display * display;
Colormap colormap;
Window root, window;
Pixmap object_pixmaps[NUM_OBJECTS];
int screen, black, white, windowwidth, windowheight, has_color;
GC whitegc, blackgc;
GC colorgc[MAX_COLORS];
XEvent event;
char key[1024];
KeySym keysym;
XComposeStatus composestatus;
Cursor cursor[NUM_CURSORS];
Pixmap cursor_bitmap[NUM_CURSORS], cursor_mask[NUM_CURSORS];


#define EVENT_MASK (KeyPressMask | ExposureMask | ButtonPressMask | PointerMotionMask)
#define VISUAL (Visual *)CopyFromParent


void playsound(int which)
{
#ifdef SOUND
  int i, found;
  
  found = -1;
  
  for (i = 0; i < MIX_CHANNELS; i++)
    {
      if (!Mix_Playing(i))
	found = i;
    }
  
  if (found == -1)
    found = randnum(MIX_CHANNELS);
  
  Mix_PlayChannel(found, samples[which], 0);
  /* Mix_Volume(found, 8); */
#endif
}


/* Beep: (was flash and beep on the Atari) */

void complain(void)
{
  playsound(SND_BUZZER);
}


/* Clear the screen: */

void erasewindow(void)
{
  XFillRectangle(display, window, blackgc, 0, 0, windowwidth, windowheight);
}


/* Get a color, or some other color, or even some other color...
   it depends on what we have available to us: */

unsigned long MyAllocNamedColor(Display *display, Colormap colormap,
                                char* colorname, unsigned long default_color,
                                int has_color)
{
  if (has_color == 0)
    return(default_color);
  else
    return(AllocNamedColor(display, colormap, colorname, default_color));
}


/* Clears seen-colors list: */

void color_clear(void)
{
  num_seen_colors = 0;
}


/* Looks for a color in the seen-colors list: */

int color_seen(unsigned int red, unsigned int green, unsigned int blue)
{
  int i, found;
  
  found = -1;
  
  for (i = 0; i < num_seen_colors; i++)
    {
      if (color_list[i].red == red &&
          color_list[i].green == green &&
          color_list[i].blue == blue)
        found = i;
    }
  
  return found;
}


/* Add a color to the seen-colors list: */

int color_add(unsigned int red, unsigned int green, unsigned int blue,
               unsigned long pixel, int owner)
{
  color_list[num_seen_colors].red = red;
  color_list[num_seen_colors].green = green;
  color_list[num_seen_colors].blue = blue;
  color_list[num_seen_colors].pixel = pixel;
  color_list[num_seen_colors].owner = owner;
  
  num_seen_colors++;
  
  if (num_seen_colors > MAX_COLORS)
    {
      fprintf(stderr, "Too many colors!  Increase COLOR_DIVIDE!\n");
      exit(1);
    }
  
  return(num_seen_colors - 1);
}


/* Setup the application: */

void setup(char * server)
{
  int i, x, y, width, height, red, green, blue, color_pos, temp_depth,
    tempint1, tempint2, tempint3, tempint4;
  char title[1024], file[128], temp[512];
  Visual * temp_visual = CopyFromParent;
  FILE * fi;
  XColor xcol, blackxcolor, whitexcolor;
  XGCValues xgcv;
  unsigned long color_want;
#ifdef JOYSTICK
  char axes, buttons;
#endif

  
  
  /* Connect to display: */
  
  display = ConnectToServer(server, &screen, &root);
  if (display == NULL)
    {
      perror(server);
      exit(1);
    }


  /* Get our primitve colors: */

  black = BlackPixel(display, screen);
  white = WhitePixel(display, screen);


  /* Set the size of the window: */
  
  windowwidth = WIDTH * 48;
  windowheight = (HEIGHT + 2) * 48;
  

  /* Open window: */

  window = OpenWindow(display, root, 10, 10, windowwidth, windowheight,
		      CopyFromParent, black, EVENT_MASK, VISUAL);
  
  sprintf(title, "Gem Drop X!");
  SetStandardHints(display, window, "Gem Drop X", title, 10, 10,
		   windowwidth, windowheight);
  
  
  /* Create GC's: */
  
  whitegc = CreateGC(display, window, white, black);
  blackgc = CreateGC(display, window, black, white);
  
  has_color = 0;
  
  if (SetUpVisual(display, screen, &temp_visual, &temp_depth))
    {
      if (!SetUpColormap(display, screen, window, temp_visual,
			 &colormap))
	{
	  fprintf(stderr, "Could not create a colormap!\n");
	  /* XCloseDisplay(display);
	     exit(1); */
	}
      else
	has_color = 1;
    }
  else
    {
      fprintf(stderr, "Could not find a PseudoColor visual!\n");
      /* XCloseDisplay(display);
	 exit(1); */
    }
  
  
  /* Make cursors: */
  
  XLookupColor(display, colormap, "black", &blackxcolor, &blackxcolor);
  XLookupColor(display, colormap, "white", &whitexcolor, &whitexcolor);
  
  for (i = 0; i < NUM_CURSORS; i++)
    {
      sprintf(temp, "%s/%s.xbm", GFX, cursor_filenames[i]);
      if (XReadBitmapFile(display, window, temp,
			  &tempint1, &tempint2, &cursor_bitmap[i],
			  &tempint3, &tempint4) != BitmapSuccess)
	{
	  perror(temp);
	  exit(1);
	}

      sprintf(temp, "%s/%s-mask.xbm", GFX, cursor_filenames[i]);
      if (XReadBitmapFile(display, window, temp,
			  &tempint1, &tempint2, &cursor_mask[i],
			  &tempint3, &tempint4) != BitmapSuccess)
	{
	  perror(temp);
	  exit(1);
	}
      
      cursor[i] = XCreatePixmapCursor(display, cursor_bitmap[i],
				      cursor_mask[i],
				      &blackxcolor, &whitexcolor,
				      8, 8);
    }
  
  
  /* Put us up!: */
  
  XMapWindow(display, window);
  XMapRaised(display, window);
  
  
  /* Load the object graphics: */
  
  for (i = 0; i < NUM_OBJECTS; i++)
    {
      sprintf(file, "%s/%s.ppm", GFX, object_filenames[i]);

      fi = fopen(file, "r");
      
      if (fi == NULL)
	{
	  perror(file);
	  exit(1);
	}
      
      fgets(temp, 512, fi);
      if (strcmp(temp, "P6\n") != 0)
	{
	  fprintf(stderr, "%s: not 'P6' PPM!\n", file);
	  exit(1);
	}
      
      fgets(temp, 512, fi);
      if (temp[0] == '#')
	fgets(temp, 512, fi);
      
      sscanf(temp, "%d %d", &width, &height);
      
      fgets(temp, 512, fi);
      
      
      color_clear();
      
      object_pixmaps[i] =
	XCreatePixmap(display, window, width, height, 
		      DefaultDepthOfScreen(DefaultScreenOfDisplay(display)));
      
      XFillRectangle(display, object_pixmaps[i], blackgc, 0, 0,
		     width, height);
      
      if (!SetUpColormap(display, screen, object_pixmaps[i],
			 temp_visual, &colormap))
	{
	  fprintf(stderr, "Error: Could not set up colormap!\n");
	  exit(1);
	}

      
      for (y = 0; y < height; y++)
	{
	  for (x = 0; x < width; x++)
	    {
	      red = fgetc(fi);
	      green = fgetc(fi);
	      blue = fgetc(fi);
	      
	      if (red != 0 || green != 0 || blue != 0)
		{
		  red = (red / COLOR_DIVIDE) * COLOR_DIVIDE;
		  green = (green / COLOR_DIVIDE) * COLOR_DIVIDE;
		  blue = (blue / COLOR_DIVIDE) * COLOR_DIVIDE;
		  
		  color_pos = color_seen(red, green, blue);
		  
		  if (color_pos == -1)
		    {
		      xcol.red = red * 256;
		      xcol.green = green * 256;
		      xcol.blue = blue * 256;
		      xcol.flags = DoRed | DoGreen | DoBlue;
		      
		      XAllocColor(display, colormap, &xcol);
		      
		      color_pos = color_add(red, green, blue, 
					    xcol.pixel, i);
		      color_want = xcol.pixel;
		      
		      xgcv.foreground = color_want;
		      colorgc[color_pos] = XCreateGC(display, window,
						     GCForeground, &xgcv);
		    }
		  else
		    {
		      color_want = color_list[color_pos].pixel;
		      
		      if (color_list[color_pos].owner != i)
			{
			  xgcv.foreground = color_want;
			  
			  XFreeGC(display, colorgc[color_pos]);
			  colorgc[color_pos] =
			    XCreateGC(display, object_pixmaps[i],
				      GCForeground, &xgcv);
			  
			  color_list[color_pos].owner = i;
			}
		    }
		  
		  XDrawPoint(display, object_pixmaps[i],
			     colorgc[color_pos], x, y);
		}
	    }
	}
      
      if (i == PATIENCE_GFX)
	XCopyArea(display, object_pixmaps[PATIENCE_GFX - 1], window,
		  whitegc, 0, 0, 96, 16,
		  (windowwidth - 96) / 2, (windowheight - 16) / 2);
      
      XFlush(display);
      
      fclose(fi);
    }
  
  
  /* Initial level: */
  
  level = 1;
  
  
  /* Reset explosions: */
  
  for (i = 0; i < NUM_EXPLOSIONS; i++)
    {
      explosions[i].exist = NO;
    }
  
  
  /* Init. score value table: */
  
  scorevals[0] = 0;
  scorevals[1] = 0;
  scorevals[2] = 0;
  scorevals[3] = 10;
  scorevals[4] = 20;
  scorevals[5] = 50;
  scorevals[6] = 100;
  scorevals[7] = 150;
  scorevals[8] = 200;
  scorevals[9] = 250;
  scorevals[10] = 300;
  scorevals[11] = 500;
  scorevals[12] = 1000;
  scorevals[13] = 1000;
  scorevals[14] = 5000;
  
  
  /* Reset random number generator: */
  
  randinit();
  
  
  /* Setup joystick: */

#ifdef JOYSTICK
  js_fd = open("/dev/js0", 0, O_RDONLY);
  if (js_fd < 0)
    {
      perror("opening joystick");
    }
  else
    {
      ioctl(js_fd, JSIOCGAXES, &axes);
      ioctl(js_fd, JSIOCGBUTTONS, &buttons);
      
      if (axes < 2)
	{
	  fprintf(stderr, "Not enough axes! (%d, need 2!))\n", axes);
	  exit(1);
        }
      
      if (buttons < 2)
        {
          fprintf(stderr, "Not enough buttons! (%d, need 2!))\n", buttons);
	  exit(1);
	}
      
      fcntl(js_fd, F_SETFL, O_NONBLOCK);
    }
#endif


  /* Setup sound: */
  
#ifdef SOUND
  if (SDL_Init(SDL_INIT_AUDIO) < 0)
    {
      fprintf(stderr, "Couldn't initialize SDL sound.\n%s\n",
              SDL_GetError());
      exit(1);
    }
  
  if (Mix_OpenAudio(11025, AUDIO_S8, 2, 512) < 0)
    {
      fprintf(stderr,
              "Warning: Couldn't set 11025 Hz 8-bit stereo audio.\n%s\n",
              SDL_GetError());
      exit(1);
    }
  

  /* Load sound files: */
  
  for (i = 0; i < NUM_SOUNDS; i++)
    {
      sprintf(temp, "%s/%s.wav", SOUNDS, sound_filenames[i]);
      samples[i] = Mix_LoadWAV(temp);
      if (samples[i] == NULL)
	{
	  fprintf(stderr, "Couldn't load %s: %s\n", temp, SDL_GetError());
	  exit(1);
	}
    }


  /* Load music files: */
  
  if (no_music == 0)
    {
      for (i = 0; i < NUM_MODS; i++)
	{
	  sprintf(temp, "%s/%s", SOUNDS, music_filenames[i]);
	  songs[i] = Mix_LoadMUS(temp);
	  if (songs[i] == NULL)
	    {
	      fprintf(stderr, "Couldn't load %s: %s\n", temp, SDL_GetError());
	      exit(1);
	    }
	}
    }
#endif
  
  /* Put us up!: */
  
  XMapWindow(display, window);
  XMapRaised(display, window);
}


/* Display a number using images: */

void shownumber(int num, int x, int y)
{
  int i;
  char temp[15];
  
  num = (num % 100000);
  
  sprintf(temp, "%d     ", num);
  
  for (i = 0; i < 5; i++)
    {
      XCopyArea(display, object_pixmaps[NUMBERS_GFX - 1], window,
		whitegc,
		(temp[i] - '0') * 16, 0, 16, 16,
		x + i * 16, y);
    }
}


/* Update the score in the window: */

void drawscore()
{
  XCopyArea(display, object_pixmaps[SCORE_GFX - 1], window,
	    whitegc,
	    0, 0, 48, 16,
	    0, (HEIGHT + 2) * 48 - 16);
  
  shownumber(score, 48, (HEIGHT + 2) * 48 - 16);
}


/* Pick a random block: */

int randblock(void)
{
  int i;
  
  
  /* Pick one of the main four pieces in level 1-14: */
  
  i = randnum(NUM_NORMAL_BLOCKS) + 1;
  
  
  /* Pick one of all eight pieces in levels 15-20: */
  
  if (level >= 15)
     i = randnum(NUM_ALL_BLOCKS + 1);
  
  
  /* Maybe pick a non-gem object: */
  
  if (randnum(40) < 1)
     i = randnum(NUM_SPECIALS) + NUM_ALL_BLOCKS + 1;
  
  return(i);
}


/* Draw an object graphic somewhere in the window: */

void drawblockgraphic(int x, int y, int c)
{
  if (c != 0)
    {
      XCopyArea(display, object_pixmaps[c - 1], window, whitegc,
		0, 0, 48, 48, x, y);
    }
  else
    {
      XFillRectangle(display, window, blackgc, x, y, 48, 48);
    }
}


/* Update the status icons at the bottom: */

void drawstatus()
{
  if (frozen != 0)
    drawblockgraphic((WIDTH / 2) * 48, (HEIGHT + 1) * 48, CLOCK);
  else
    drawblockgraphic((WIDTH / 2) * 48, (HEIGHT + 1) * 48, 0);
  
  if (warning != 0)
    drawblockgraphic((WIDTH / 2) * 48 + 48, (HEIGHT + 1) * 48, WARNING_GFX +
		     (clicks % 4));
  else
    drawblockgraphic((WIDTH / 2) * 48 + 48, (HEIGHT + 1) * 48, 0);    
}


/* Draw the player (it's two colors): */

void drawmangraphic(int x, int y, int c)
{
  if (c != 0)
    {
      XCopyArea(display, object_pixmaps[c - 1], window, whitegc,
		0, 0, 48, 48, x, y);
    }
}


/* Draw a block where it belongs: */

void drawblock(int x, int y)
{
  int c;
  
  
  /* Draw the block at (x, y): */
  
  c = blocks[y][x];
  
  drawblockgraphic(x * 48, y * 48, c);
}


/* Update the level number display: */

void updatelevel(void)
{
  XCopyArea(display, object_pixmaps[LEVEL_GFX - 1], window,
	    whitegc,
	    0, 0, 48, 16,
	    0, (HEIGHT + 2) * 48 - 16 - 16);
  
  shownumber(level, 48, (HEIGHT + 2) * 48 - 16 - 16);
}


/* Update the lines / needed lines displays: */

void updatelines(void)
{
  XCopyArea(display, object_pixmaps[LINES_GFX - 1], window,
	    whitegc,
	    0, 0, 48, 16,
	    WIDTH * 48 - 48 - (16 * 5), (HEIGHT + 2) * 48 - 16 - 16);
  
  shownumber(lines, WIDTH * 48 - (16 * 5), (HEIGHT + 2) * 48 - 16 - 16);

  XCopyArea(display, object_pixmaps[NEED_GFX - 1], window,
	    whitegc,
	    0, 0, 48, 16,
	    WIDTH * 48 - 48 - (16 * 5), (HEIGHT + 2) * 48 - 16);
  
  shownumber(linesneeded, WIDTH * 48 - (16 * 5), (HEIGHT + 2) * 48 - 16);
}


/* Get a key... mouse is seen as key, too!
   Maybe handle expose events
   (the original source that this was ported from was obviously
   not written for an event-based system): */

void getkey(int handle_expose)
{
  int x, y;
  
  
  strcpy(key, "");
  
  while (XPending(display))
    {
      XNextEvent(display, &event);
      
      if (event.type == KeyPress)
	{
	  /* Get the key's name: */
	  
	  XLookupString(&event.xkey, key, 1, &keysym, &composestatus);
	  
	  if (XKeysymToString(keysym) != NULL)
	    {
	      strcpy(key, XKeysymToString(keysym));
	    }
	}
      else if (event.type == Expose && handle_expose == 1)
	{
	  /* Redraw everything: */
	  
	  for (y = 0; y < HEIGHT; y++)
	    for (x = 0; x < WIDTH; x++)
	      drawblock(x, y);
	  
	  updatelines();
	  drawscore();
	  drawstatus();
	  updatelevel();
	}
      else if (event.type == ButtonPress)
	{
	  /* Mouse counts as keyboard: */
	  
	  if (event.xbutton.y >= HEIGHT * 48)
	    {
	      /* Left or right of man at the bottom counts as left/right: */
	      
	      if (event.xbutton.x < playerx * 48)
		strcpy(key, "Left");
	      else if (event.xbutton.x >= playerx * 48 + 31)
		strcpy(key, "Right");
	    }
	  else
	    {
	      /* Left or right click above man count as grab/throw: */
	      
	      if (event.xbutton.button == Button1)
		strcpy(key, "Down");
	      else
		strcpy(key, "Up");
	    }
	}
      else if (event.type == MotionNotify)
	{
	  /* Handle cursor shape: */
	  
	  if (game_playing == 0)
	    XDefineCursor(display, window, cursor[CURSOR_NOTHING]);
	  else
	    {
	      if (event.xbutton.y >= HEIGHT * 48)
		{
		  /* Left/right arrows or nothing: */
		  
		  if (event.xbutton.x < playerx * 48)
		    XDefineCursor(display, window, cursor[CURSOR_LEFT]);
		  else if (event.xbutton.x >= playerx * 48 + 31)
		    XDefineCursor(display, window, cursor[CURSOR_RIGHT]);
		  else
		    XDefineCursor(display, window, cursor[CURSOR_NOTHING]);
		}
	      else
		XDefineCursor(display, window, cursor[CURSOR_ACTION]);
	    }
	}
    }
}


/* Wait until joystick buttons are released: */

void eatjoybuttons(void)
{
#ifdef JOYSTICK
  do
    {
      read(js_fd, &js, JS_RETURN);
    }
  while (js.buttons != 0);
#endif
}


/* Show the title... let them change the level: */

int title(void)
{
  int quit, ok, title_width, title_height, tempint, height,
    author_width, author_height, author_x, author_y, author,
    author_xm, author_ym, sine_timer, i, credits_width, credits_height;
  Window tempwindow;
  struct timeval now, then;
  long time_padding;

  
  /* Find out size of bitmaps we're using in the title screen: */
  
  XGetGeometry(display, object_pixmaps[TITLE_GFX - 1], &tempwindow,
	       &tempint, &tempint, &title_width, &title_height, &tempint,
	       &tempint);
  
  XGetGeometry(display, object_pixmaps[AUTHOR_GFX - 1], &tempwindow,
	       &tempint, &tempint, &author_width, &author_height, &tempint,
	       &tempint);
  
  XGetGeometry(display, object_pixmaps[CREDITS_GFX - 1], &tempwindow,
	       &tempint, &tempint, &credits_width, &credits_height, &tempint,
	       &tempint);
  
  author_x = WIDTH * 48 - author_width;
  author_y = HEIGHT * 48 - author_height - randnum(10) - 30;
  
  
  /* Clear the screen: */
  
  erasewindow();
  
  
  /* Draw credits / title / version: */

  XCopyArea(display, object_pixmaps[CREDITS_GFX - 1], window,
	    whitegc,
	    0, 0, credits_width, credits_height,
	    (WIDTH * 48 - credits_width) / 2,
	    (HEIGHT * 48 - credits_height) / 2);
  
  
  /* Draw the currently-selected level: */
  
  updatelevel();
  
  XFlush(display);
  
  
  /* Init. animation variables: */
  
  author = 0;
  height = 0;
  do
    {
      author_xm = -randnum(3);
    }
  while (author_xm == 0);
  author_ym = randnum(6) - 3;
  
  
  /* We haven't quit and we haven't started a game: */
  
  quit = NO;
  ok = NO;
  
  
  /* Title animation loop: */
  
  sine_timer = 500 - title_height;
  
  do
    {
      gettimeofday(&then, NULL);
      
      
      /* Show more and more of the title: */
	  
      height = height + 2;
      if (height > title_height)
	height = title_height;
      
      
      /* Draw it: */
      
      sine_timer++;
      
      if (sine_timer < 500)
	{
	  XCopyArea(display, object_pixmaps[TITLE_GFX - 1], window,
		    whitegc,
		    0, 0, title_width, title_height,
		    (WIDTH * 48 - title_width) / 2, -title_height + height);
	}
      else
	{
	  for (i = 0; i < title_height; i++)
	    {
	      XCopyArea(display, object_pixmaps[TITLE_GFX - 1], window,
			whitegc,
			0, i, title_width, 1,
			((WIDTH * 48 - title_width) / 2 + 
			 sin(M_PI * ((i + sine_timer) * 5) / 180.0) * 5.0),
			i);
	    }
	}
      
      /* Hmm!? */
      
      author = author + 1;
      
      if (author > 1000)
	{
	  XFillRectangle(display, window, blackgc, author_x, author_y,
			 author_width, author_height);
	  
	  author_x = author_x + author_xm;
	  if (author_x < 0)
	    {
	      author_x = 0;
	      do
		{
		  author_xm = randnum(3);
		}
	      while (author_xm == 0);
	    }
	  if (author_x > WIDTH * 48 - author_width)
	    {
	      author_x = WIDTH * 48 - author_width;
	      do
		{
		  author_xm = -randnum(3);
		}
	      while (author_xm == 0);
	    }
	  
	  author_y = author_y + author_ym;
	  if (author_y < windowheight / 2)
	    {
	      author_y = windowheight / 2;
	    }
	  if (author_y > HEIGHT * 48 - author_height)
	    {
	      author_y = HEIGHT * 48 - author_height;
	      author_ym = -author_ym;
	    }
	  
	  author_ym = author_ym + 1;
	  if (author_ym > 10)
	    author_ym = 10;
	  
	  if (author < 1500)
	    {
	      XCopyArea(display, object_pixmaps[AUTHOR_GFX - 1], window,
			whitegc,
			0, 0, author_width, author_height,
			author_x, author_y);
	    }
	  else
	    {
	      author = 0;
	    }
	}
      
      
      /* Check for keypresses: */
      
      getkey(0);
      
      if (strcmp(key, "Escape") == 0 ||
	  strcasecmp(key, "q") == 0)
	{
	  /* Escape to quit: */
	  
	  ok = YES;
	  quit = YES;
	}
      else if (strcasecmp(key, "L") == 0)
	{
	  /* L for level select: */
	  
	  level = level + 1;
	  if (level > max_level)
	    level = 1;
	  
	  playsound(SND_LEVELSELECT);
	  
	  updatelevel();
	}
      else if (strcmp(key, "Return") == 0 ||
	       strcmp(key, "space") == 0)
	{
	  /* Return or Space to begin: */
	  
	  ok = YES;
	}
      else if (strcasecmp(key, "A") == 0)
	{
	  /* Hmm!? */
	  
	  if (author < 1000)
	    author = 1000;
	  else
	    author = 1495;
	}

#ifdef JOYSTICK      
      if (js_fd >= 0)
	{
	  read(js_fd, &js, JS_RETURN);
      
	  if (js.buttons != 0)
	    ok = YES;
	}
#endif

      
      XFlush(display);
      
      
      /* Keep framerate exact: */
      
      gettimeofday(&now, NULL);
      
      time_padding = FRAMERATE - ((now.tv_sec - then.tv_sec) * 1000000 +
				  (now.tv_usec - then.tv_usec));
      
      if (time_padding > 0)
        usleep(time_padding);


      /* Play music: */
#ifdef SOUND
      if (no_music == 0)
	{
	  if (!Mix_PlayingMusic())
	    Mix_PlayMusic(songs[MOD_TITLE]);
	  /* Mix_VolumeMusic(8); */
	}
#endif
    }
  while (ok != YES);
  
  eatjoybuttons();
  
  return(quit);
}


/* See if you're happy or sad...  Depends on if there are any blocks
   close to the bottom: */

void checkhappy()
{
  int x, y;
  
  happy = YES;
  for (y = HEIGHT - (HEIGHT / 3); y < HEIGHT; y++)
    {
      for (x = 0; x < WIDTH; x++)
	{
	  if (blocks[y][x] != 0)
	    happy = NO;
	}
    }
}


/* Init this level (randomly place blocks, etc.) */

void initlevel(void)
{
  int x, y, yy;
  
  
  playsound(SND_BEGIN);
  
  
  /* Erase all blocks: */
  
  for (y = 0; y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      blocks[y][x] = 0;
  
  
  /* How low should they go? */
  
  yy = level;
  if (level > 14)
    yy = yy - (HEIGHT - 2);
  
  if (yy > HEIGHT - 2)
    yy = HEIGHT - 2;
  
  
  /* Place random blocks: */
  
  for (y = 0; y <= yy; y++)
    for (x = 0; x < WIDTH; x++)
      blocks[y][x] = randblock();
  
  
  /* Draw all blocks: */
  
  for (y = 0; y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      drawblock(x, y);
  
  
  /* Init level variables: */
  
  leveldone = NO;
  
  carrying = 0;
  howmany = 0;
  frozen = 0;
  warning = NO;
  firstround = NO;
  
  
  /* Start out happy or not, depending on where the pieces are: */
  
  checkhappy();

  
  /* How many lines do you need / have? */
  
  lines = 0;
  linesneeded = (level * 3) + 2;
  
  
  /* Draw the rest of the game screen stuff: */
  
  drawscore();
  updatelines();
  drawstatus();
  updatelevel();
}


/* Erase player: */

void eraseyou(int x)
{
  XFillRectangle(display, window, blackgc, x * 48 - 48, HEIGHT * 48,
		 48 * 3, 48);
}


/* Draw player and objects he's carrying: */

void drawyou(int x)
{
  int y;
  
  
  y = HEIGHT * 48;
  
  if (howmany < 3)
    {
      /* Happy?  Or sad? */
      
      if (happy == YES)
	{
	  drawmangraphic(x * 48, y, HAPPY_GFX);
	}
      else
	{
	  drawmangraphic(x * 48, y, SAD_GFX);
	}
    }
  
  
  if (carrying != 0)
    {
      drawblockgraphic(x * 48 + 48, y, carrying);
      
      if (howmany >= 2)
	drawblockgraphic(x * 48 - 48, y, carrying);
      
      if (howmany >= 3)
	drawblockgraphic(x * 48, y, carrying);
    }
}


/* Assign an explosion: */

void explodeblock(int x, int y, int explosionwait)
{
  /* Pick an explosion entity to use: */
  
  whichexplosion = whichexplosion + 1;
  
  if (whichexplosion == NUM_EXPLOSIONS)
    whichexplosion = 0;
  
  
  /* Init. its values: */
  
  explosions[whichexplosion].exist = 1;
  explosions[whichexplosion].anim = -explosionwait;
  explosions[whichexplosion].animrate = 0;
  explosions[whichexplosion].x = x;
  explosions[whichexplosion].y = y;
}


/* See if two objects match: */

int same(int a, int b)
{
  int match;
  
  
  /* A match if it's the same, or the object (A) is a special object: */
  
  match = NO;
  
  if (a == b || a > NUM_ALL_BLOCKS || b > NUM_ALL_BLOCKS)
    match = YES;
  
  return(match);
}


/* Kill a block (may call itself recursively!) */

int killblock(int x, int y, int killed)
{
  int c, explosionwait;
  
  
  /* Values we use a lot later: */
  
  explosionwait = killed;
  c = blocks[y][x];
  
  
  if (c != 0)
    {
      /* Remove the block: */
      
      blocks[y][x] = 0;
      
      
      /* Put an explosion there: */
      
      explodeblock(x, y, explosionwait);
      
      
      if (c == BOMB)
	{
	  /* If it's a bomb, explode stuff next to it: */
	  
          playsound(SND_BOMB);
	  
	  if (y > 0)
	    {
	      blocks[y - 1][x] = 0;
	      explodeblock(x, y - 1, explosionwait);
	    }
	  
	  if (y < HEIGHT - 1)
	    {
	      blocks[y + 1][x] = 0;
	      explodeblock(x, y + 1, explosionwait);
	    }
	  
	  if (x > 0)
	    {
	      blocks[y][x - 1] = 0;
	      explodeblock(x - 1, y, explosionwait);
	    }
	  
	  if (x < WIDTH - 1)
	    {
	      blocks[y][x + 1] = 0;
	      explodeblock(x + 1, y, explosionwait);
	    }
	}
      else if (c == CLOCK)
	{
	  /* Hit a clock!  Freeze the game! */
	     
	  playsound(SND_CLOCK);
	  
	  frozen = 50;
	}
      else if (c == WILDCARD)
	{
	  /* Hit a wildcard - play a noise... the rest comes natural: */
	  
	  playsound(SND_WILDCARD);
	}
      
      
      /* Kill stuff next to you if they match! */
      
      if (y > 0)
	{
	  if (same(blocks[y - 1][x], c) == YES)
	    killed = killblock(x, y - 1, killed + 1);
	}
      
      if (y < HEIGHT - 1)
	{
	  if (same(blocks[y + 1][x], c) == YES)
	    killed = killblock(x, y + 1, killed + 1);
	}
      
      if (x > 0)
	{
	  if (same(blocks[y][x - 1], c) == YES)
	    killed = killblock(x - 1, y, killed + 1);
	}
      
      if (x < WIDTH - 1)
	{
	  if (same(blocks[y][x + 1], c) == YES)
	    killed = killblock(x + 1, y, killed + 1);
	}
    }
  
  if (killed > 14)
    killed = 14;
  
  return(killed);
}


/* Throw your gems: */

void throw(int x)
{
  int lasty, killed;
  int y, c, last, nextlast, ytop, ybot, ok, doit;
  
  
  if (carrying != 0)
    {
      last = 0;
      nextlast = 0;
      lasty = -1;
      
      
      /* Find the lowest point that they'll attach to: */
      
      for (y = 0; y < HEIGHT; y++)
	{
	  c = blocks[y][x];
	  
	  if (c != 0)
	    {
	      nextlast = last;
	      last = c;
	      lasty = y;
	    }
	}
      
      
      /* See if there's a match: */
      
      ok = NO;
      
      if (same(last, carrying) == YES)
	{
	  if (same(nextlast, carrying) == YES || howmany > 1)
	    ok = YES;
	}
      
      doit = YES;
      
      ybot = lasty + 1 + howmany - 1;
      
      
      /* Don't go past the bottom: */
      
      if (ybot > 10)
	{
	  doit = NO;
	  ybot = 10;
	  if (ok == YES || howmany > 2)
	    doit = YES;
	}
      
      
      /* These'll fit?  Put them on the screen: */
      
      if (doit == YES)
	{
	  for (y = lasty + 1; y <= ybot; y++)
	    {
	      blocks[y][x] = carrying;
	      drawblock(x, y);
	    }
	}
      
      
      /* See if it's a match of 3 or more: */
      
      ok = NO;
      
      if (same(last, carrying) == YES)
	{
	  if (same(nextlast, carrying) == YES || howmany > 1)
	    ok = YES;
	}
      
      if (howmany > 2)
	ok = YES;
      
      
      /* It IS! */
      
      if (ok == YES)
	{
	  ytop = 0;
	  for (y = 0; y <= ybot; y++)
	    {
	      if (blocks[y][x] != carrying)
		ytop = y + 1;
	    }
	  
	  killed = killblock(x, ybot, 1);
	  
	  score = score + scorevals[killed];
	  
	  lines = lines + 1;
	  
	  drawscore();
	  updatelines();	
	  playsound(SND_GOT);
	}
      
      if (doit == YES)
	{
	  carrying = 0;
	  howmany = 0;
	  
	  playsound(SND_THROW);
	}
    }
  else
    {
      complain();
    }
  
  
  /* See if the level's done!? */
  
  if (lines >= linesneeded)
    leveldone = YES;
}


/* Grab some gems */

void grab(int x)
{
  int y, c, last, lasty, ok;
  
  
  /* Find the lowest gem on the column: */
  
  last = 0;
  lasty = 0;
  
  for (y = 0; y < HEIGHT; y++)
    {
      c = blocks[y][x];
      if (c != 0)
	{
	  last = c;
	  lasty = y;
	}
    }
  
  
  /* See if we got one: */
  
  if (last == 0 || last > NUM_ALL_BLOCKS)
    {
      /* Nope! */
      
      complain();
    }
  else
    {
      /* Yep!: */
      
      if (last != carrying && carrying != 0)
	{
	  /* Not the same as what we're carrying, though! */
	  
	  complain();
	}
      else
	{
	  /* Grab it: */
	  
	  playsound(SND_GRAB);
	  
	  carrying = last;
	  blocks[lasty][x] = 0;
	  drawblock(x, lasty);
	  howmany = howmany + 1;
	  
	  
	  /* Grab any of the same type that are above it: */
	  
	  do
	    {
	      ok=0;
	      lasty = lasty - 1;
	      if (lasty >= 0)
		{
		  if (blocks[lasty][x] == last)
		    {
		      blocks[lasty][x] = 0;
		      drawblock(x, lasty);
		      ok = 1;
		      howmany = howmany + 1;
		    }
		}
	    }
	  while (ok != 0);
	}
    }
}


/* Add more gems at the top of the screen: */

void addmore()
{
  int x, y;
  

  /* See if the game's over: */
  
  for (x = 0; x < WIDTH; x++)
    {
      if (blocks[HEIGHT - 1][x] != 0)
	gameover = YES;
    }
  
  
  if (gameover == NO)
    {
      /* Push the existing ones down: */
      
      for (y = HEIGHT - 1; y > 0; y--)
	{
	  for (x = 0; x < WIDTH; x++)
	    {
	      blocks[y][x] = blocks[y - 1][x];
	      drawblock(x, y);
	    }
	}
      
      
      /* Add random ones to the top: */
      
      for (x = 0; x < WIDTH; x++)
	{
	  blocks[0][x] = randblock();
	  drawblock(x, 0);
	}
    }
}


/* Update the explosion animations: */

int drawexplosions(void)
{
  int i, any;
  
  
  /* We'll say if there are any more or not: */
  
  any = 0;
  
  
  for (i = 0; i < NUM_EXPLOSIONS; i++)
    {
      if (explosions[i].exist == YES)
	{
	  /* (There are some!) */
	  
	  any = 1;
	  
	  
	  /* There's an animation slow-down... */
	  
	  explosions[i].animrate++;
	  
	  if (explosions[i].animrate >= EXPLOSION_SLOW_VAL)
	    {
	      explosions[i].animrate = 0;
	      explosions[i].anim++;
	      
	      if (explosions[i].anim >= NUM_EXPLOSION_GFX)
		{
		  /* It's gone!  Draw whatever was/is behind it: */
		  
		  explosions[i].exist = NO;
		  drawblock(explosions[i].x, explosions[i].y);
		}
	      else if (explosions[i].anim >= 0)
		{
		  /* Draw the animation frame: */
		  
		  drawblockgraphic(explosions[i].x * 48, explosions[i].y * 48,
				   NUM_ALL_BLOCKS + NUM_SPECIALS + 1 +
				   explosions[i].anim);
		}
	    }
	}
    }
  
  XFlush(display);
  
  return(any);
}      


/* End-of-level effect (major destruction, dude!) */

void levelendfx(int yourx)
{
  int x, y, any, win;
  long time_padding;
  struct timeval now, then;
  
  
  /* Let all of old the explosions "fizzle out"... */
  
  do
    {
      gettimeofday(&then, NULL);
      
      
      /* Update explosions: */
      
      any = drawexplosions();
      
      XFlush(display);
      
      
      /* Keep framerate exact: */
      
      gettimeofday(&now, NULL);
      
      time_padding = (FRAMERATE * 2) - ((now.tv_sec - then.tv_sec) * 1000000 +
					(now.tv_usec - then.tv_usec));
      
      if (time_padding > 0)
        usleep(time_padding);
    }
  while(any == 1);
  
  
  /* Toggle value for winning animation: */
  
  win = 0;
  
  
  /* Explode from the top to the bottom: */
  
  playsound(SND_WIN);
  
  for (y = 0; y < HEIGHT; y++)
    {
      gettimeofday(&then, NULL);
      
      
      /* Erase this row: */
      
      for (x = 0; x < WIDTH; x++)
	{
	  blocks[y][x] = 0;
	  drawblock(x, y);
	}
      
      
      /* Add some explosions: */
      
      for (x = 0; x < WIDTH; x++)
	{
	  if (randnum(10) < 6)
	    explodeblock(x, y, -randnum(10));
	}
      
      
      /* Animate the dude: */
      
      win = 1 - win;
      drawmangraphic(yourx * 48, HEIGHT * 48, WIN1_GFX + win);
      
      
      /* Update the explosions: */
      
      drawexplosions();
      
      XFlush(display);
      
      
      /* Keep framerate exact: */
      
      gettimeofday(&now, NULL);
      
      time_padding = (FRAMERATE * 2) - ((now.tv_sec - then.tv_sec) * 1000000 +
					(now.tv_usec - then.tv_usec));
      
      if (time_padding > 0)
        usleep(time_padding);
    }
  
  
  /* Let all of the explosions "fizzle out"... */
  
  do
    {
      gettimeofday(&then, NULL);
      
      
      /* Update explosions: */
      
      any = drawexplosions();
      
      
      /* Draw man: */
      
      win = 1 - win;
      drawmangraphic(yourx * 48, HEIGHT * 48, WIN1_GFX + win);
      
      XFlush(display);
      
      
      /* Keep framerate exact: */
      
      gettimeofday(&now, NULL);
      
      time_padding = (FRAMERATE * 2) - ((now.tv_sec - then.tv_sec) * 1000000 +
					(now.tv_usec - then.tv_usec));
      
      if (time_padding > 0)
        usleep(time_padding);
    }
  while(any == 1);
}


/* Level 15 effect */

void level15fx()
{
  int x;
  long time_padding;
  struct timeval now, then;
  
  
  XFillRectangle(display, window, blackgc, 0, 0, windowwidth, windowheight);
  
  for (x = windowwidth; x >= -48; x = x - 8)
    {
      gettimeofday(&then, NULL);
      
      
      /* Draw player: */
      
      howmany = 2;
      
      XFillRectangle(display, window, blackgc,
		     x, windowheight / 2 - 16, 56, 64);
      
      drawmangraphic(x, windowheight / 2 - 16, SAD_GFX);
      
      XCopyArea(display, object_pixmaps[UHOH_GFX - 1], window,
		whitegc,
		0, 0, 48, 16,
		x, windowheight / 2 - 16 + 48);
      
      
      XFlush(display);
      
      /* Keep framerate exact: */
      
      gettimeofday(&now, NULL);
      
      time_padding = FRAMERATE - ((now.tv_sec - then.tv_sec) * 1000000 +
				  (now.tv_usec - then.tv_usec));
      
      if (time_padding > 0)
        usleep(time_padding);
    }
  
}


/* MAIN GAME FUNCTION!!!! */

void play()
{
  int oact, q, x, y, toggle, ojsx, ojsbuttons, jstimer, win, i;
  struct timeval now, then;
  long time_padding;
  
  
  /* Init the game variables: */
  
  initlevel();
  clicks = 0;
  playerx = 5;
  gameover = NO;
  win = NO;
  oact = 0 ;
  score = 0;
  
  
  /* Draw you! */
  
  drawyou(playerx);
  
  
  ojsx = 128;
  ojsbuttons = 0;
  jstimer = 0;
  
  
  /* MAIN GAME LOOP: */
  
  do
    {
      gettimeofday(&then, NULL);
      
      
      /* Get any keys: */
      
      getkey(1);

#ifdef JOYSTICK
      if (js_fd >= 0)
	{
          read(js_fd, &js, JS_RETURN);
	  
          if (js.x < 64 && (ojsx >= 64 || jstimer == STICKWAIT - 1))
	    strcpy(key, "Left");
          else if (js.x > 192 && (ojsx <= 192 || jstimer == STICKWAIT - 1))
	    strcpy(key, "Right");
	  
          if ((js.buttons & 0x02) && (ojsbuttons & 0x02) == 0)
	    strcpy(key, "Down");
          else if ((js.buttons & 0x01) && (ojsbuttons & 0x01) == 0)
	    strcpy(key, "Up");
          else if (((js.buttons & 0x04) && (ojsbuttons & 0x04) == 0) ||
	           ((js.buttons & 0x08) && (ojsbuttons & 0x08) == 0))
	    strcpy(key, "Return");
          
          if (js.x == ojsx)
	    {
	      jstimer++;
	      if (jstimer >= STICKWAIT)
	        jstimer = 0;
	    }
          else
	    jstimer = 0;
	  
	  ojsx = js.x;
	  ojsbuttons = js.buttons;
	}
#endif
      
      if (strlen(key) != 0)
	{
	  if (strcmp(key, "Escape") == 0 ||
	      strcasecmp(key, "q") == 0)
	    {
	      /* Escape or Q to quit: */
	      
	      gameover = YES;
	    }
	  else if (strcmp(key, "KP_Right") == 0 ||
		   strcmp(key, "Right") == 0 ||
		   strcasecmp(key, "L") == 0)
	    {
	      /* Right to move you right */
	      
	      eraseyou(playerx);
	      playerx++;
	      
	      
	      /* Wrap around: */
	      
	      if (playerx > WIDTH - 1)
		playerx = 0;
	    }
	  else if (strcmp(key, "KP_Left") == 0 ||
		   strcmp(key, "Left") == 0 ||
		   strcasecmp(key, "K") == 0)
	    {
	      /* Left to move you left: */
	      
	      eraseyou(playerx);
	      playerx--;
	      
	      
	      /* Wrap around: */
	      
	      if (playerx < 0)
		playerx = WIDTH - 1;
	    }
	  else if (strcmp(key, "KP_Up") == 0 ||
		   strcmp(key, "Up") == 0 ||
		   strcasecmp(key, "A") == 0)
	    {
	      /* Up to throw: */
	      
	      eraseyou(playerx);
	      throw(playerx);
	    }
	  else if (strcmp(key, "KP_Down") == 0 ||
		   strcmp(key, "Down") == 0 ||
		   strcasecmp(key, "Z") == 0)
	    {
	      /* Down to grab: */
	      
	      eraseyou(playerx);
	      grab(playerx);
	    }
	  else if (strcmp(key, "Return") == 0)
	    {
	      /* Return to get more gems NOW!: */
	      
	      firstround = YES;
	      frozen = NO;
	      clicks = 32767;
	    }
	  else if (strcmp(key, "space") == 0 ||
		   strcasecmp(key, "P") == 0)
	    {
	      /* Space or P to pause... wait for keypress to continue: */
	      
	      eraseyou(playerx);
	      
	      toggle = 0;

#ifdef SOUND	      
	      for (i = 0; i < MIX_CHANNELS; i++)
		Mix_HaltChannel(i);
	      
	      if (no_music == 0)
		Mix_HaltMusic();
#endif

	      do
		{
		  gettimeofday(&then, NULL);
		  
		  
		  /* Pause for a frame: */
		  
		  getkey(1);
		  
		  
		  /* Show the word "paused": */
		  
		  XCopyArea(display, object_pixmaps[PAUSED_GFX - 1], window,
			    whitegc, 0, 0, 48, 16,
			    (WIDTH * 48 - 48) / 2, (HEIGHT + 1) * 48);
		  
		  XFlush(display);

		  
		  /* Keep framerate exact: */
		  
		  gettimeofday(&now, NULL);
		  
		  time_padding = FRAMERATE -
		    ((now.tv_sec - then.tv_sec) * 1000000 +
		     (now.tv_usec - then.tv_usec));
		  
		  if (time_padding > 0)
		    usleep(time_padding);
		}
	      while (strlen(key) == 0);
	      
	      XFillRectangle(display, window, blackgc,
			     (WIDTH * 48 - 48) / 2, (HEIGHT + 1) * 48,
			     48, 16);
	    }
	  
	  
	  /* Draw you again, just in case: */
	  
	  drawyou(playerx);
	}
      
      
      /* Draw explosions: */
      
      drawexplosions();
      
      XFlush(display);
      
      
      /* Move stuff if need be: */
      
      if (frozen == 0)
	{
	  /* No clock... so keep counting til we move stuff down: */
	  
	  checkhappy();
	  
	  clicks = clicks + 1;
	  
	  
	  /* The higher the level, the faster stuff comes: */
	  
	  if (level < 5)
	    q = level * 60;
	  else if (level < 15)
	    q = level * 25;
	  else
	    q = (level - 2) * 20;
	  
	  
	  /* Warn them first... */
	  
	  if (clicks >= 370 - q && firstround == YES)
	    {
	      warning = YES;
	    }
	  
	  
	  /* Drop stuff down: */
	  
	  if (clicks >= 400 - q)
	    {
	      if (firstround == YES)
		{
		  addmore();
		  playsound(SND_BEGIN);
		}
	      
	      clicks = 0;
	      firstround = YES;
	      
	      warning = NO;
	    }
	}
      else
	{
	  /* Count down the clock... */
	  
	  happy = YES;
	  
	  frozen = frozen - 1;
	}
      
      
      drawstatus();

      
      /* See if the level's complete! */
      
      if (leveldone == YES)
	{
	  /* Do the end-of-level effect: */
	  
	  levelendfx(playerx);
	  
	  
	  /* Increment the level: */
	  
	  level = level + 1;
	  if (level > 20)
	    {
	      gameover = YES;
	      win = YES;
	    }
	  
	  if (level > max_level)
	    max_level = level;
	  
	  
	  /* Do the level 15 effect: */
	  
	  if (level == 15)
	    level15fx();
	  
	  
	  /* Reset the level! */
	  
	  initlevel();
	  clicks = 0;
	  updatelevel();
	}

      XFlush(display);
      

      /* Keep framerate exact: */
      
      gettimeofday(&now, NULL);
      
      time_padding = FRAMERATE - ((now.tv_sec - then.tv_sec) * 1000000 +
				  (now.tv_usec - then.tv_usec));
      
      if (time_padding > 0)
	usleep(time_padding);
      
      
      /* Play music: */
#ifdef SOUND
      if (no_music == 0)
	{
	  if (!Mix_PlayingMusic())
	    Mix_PlayMusic(songs[MOD_GAME1 + randnum(NUM_GAME_MODS)]);
	  /* Mix_VolumeMusic(4); */
	}
#endif
    }
  while (gameover == NO);
  
  
#ifdef SOUND
  if (no_music == 0)
    Mix_HaltMusic();
#endif
  
  if (win == NO)
    {
      /* End of game effect: */
      
      playsound(SND_GAMEOVER);
      
      happy = NO;
      drawyou(playerx);
      
      
      /* Dump bricks down at you!: */
      
      for (y = 0; y < HEIGHT; y++)
	{
	  gettimeofday(&then, NULL);
	  
	  for (x = 0; x < WIDTH; x++)
	    {
	      drawblockgraphic(x * 48, y * 48, BRICK_GFX);
	    }
	  
	  XFlush(display);
	  
	  
	  /* Keep framerate exact: */
	  
	  gettimeofday(&now, NULL);
	  
	  time_padding = FRAMERATE - ((now.tv_sec - then.tv_sec) * 1000000 +
				      (now.tv_usec - then.tv_usec));
	  
	  if (time_padding > 0)
	    usleep(time_padding);
	}
    }
  else
    {
      /* Win game effect: */
      
      playsound(SND_APPLAUSE);
      
      XCopyArea(display, object_pixmaps[CONGRATULATIONS_GFX - 1], window,
		whitegc, 0, 0, 192, 64,
		windowwidth / 2 - 96, windowheight / 2 - 32);
      
      XFlush(display);
    }
  
  /* Wait for a keypress: */
  
  do
    {
      getkey(0);
#ifdef JOYSTICK
      if (js_fd >= 0)
	{
	  read(js_fd, &js, JS_RETURN);
	  if (js.buttons != 0)
	    strcpy(key, ".");
	}
#endif
    }
  while (strlen(key) == 0);

  eatjoybuttons();
}


/* Quit the application: */

void quitapp()
{
  XCloseDisplay(display);
}


/* Usage error, and quit: */

void usage(void)
{
  fprintf(stderr, "Usage: gemdropx [-nomusic] [display] | -version | -help");
  fprintf(stderr, "\n\n");
  exit(0);
}


/* MAIN FUNCTION */

int main(int argc, char * argv[])
{
  int quit, ready;
  char server[1024], datafile[1024];
  FILE * fi;
#ifdef SOUND
  SDL_version sdlver;
#endif
  
  
  no_music = 0;
  
  if (argc == 1)
    {
      /* Default server: */
      
      strcpy(server, ":0.0");
    }
  else if (argc == 2 || argc == 3)
    {
      /* -version or -help or a server specification?? */
      
      if (strcmp(argv[1], "-version") == 0)
	{
	  printf("\nGem Drop X 0.5\n\n");
	  printf("April 4, 1999\n");
	  printf("by Bill Kendrick\n");
	  printf("New Breed Software, (c) 1997-1999\n\n");
	  
	  printf("Most graphics by Bernhard Trummer\n");
	  printf("bernhard.trummer@gmx.net\n\n");
	  
	  printf("Visit our website: http://www.newbreedsoftware.com/\n\n");
	  
#ifdef JOYSTICK
	  printf("Joystick driver version %d.%d.%d.\n\n",
		 (JS_VERSION & 0xFF0000) >> 16,
		 (JS_VERSION & 0x00FF00) >> 8,
		 (JS_VERSION & 0x0000FF));
#endif

#ifdef SOUND
	  SDL_VERSION(&sdlver);
	  printf("SDL version %d.%d.%d\n\n", sdlver.major,
		 sdlver.minor, sdlver.patch);
#endif

	  exit(0);
	}
      else if (strcmp(argv[1], "-help") == 0)
	{
	  printf("GEM DROP X HELP\n");
	  printf("How To Play:\n");
	  printf("  Use the man to grab and throw gems.\n");
	  printf("  Match 3+ in a column when you throw to get a line.\n");
	  printf("  Get enough lines to beat the level.\n");
	  printf("  Gems come down at you from the top.\n");
	  printf("  If the screen fills, the game ends.\n\n");
	  
	  printf("Special Pieces:  (You can't grab them)\n");
	  printf("  Activate them by including them in a match.\n");
	  printf("  - Bombs explode.\n");
	  printf("  - Clocks stop the gems from coming for a while.\n");
	  printf("  - Wildcards (question-marks) make for more matches.\n\n");
	  
	  printf("Controls:\n");
	  printf("  Left/Right - Move left/right\n");
	  printf("  K/L        - Move left/right\n");
	  printf("  Up/Down    - Throw/Grab\n");
	  printf("  A/Z        - Throw/Grab\n");
	  printf("  Return     - Get more gems immediately\n");
	  printf("  Space / P  - Pause\n");
	  printf("  S          - Toggle sound\n");
	  printf("  Q/Escape   - Abort game\n\n");

	  printf("Mouse:\n");
	  printf("  Click Left/Right of Man - Move left/right\n");
	  printf("  Left-click Above Man    - Grab\n");
	  printf("  Right-click Above man   - Throw\n\n");
#ifdef JOYSTICK

	  printf("Joystick:\n");
	  printf("  Left/Right - Move left/right\n");
	  printf("  Button 1/2 - Throw/Grab\n");
	  printf("  Button 3/4 - Get more gems immediately\n\n");
#endif
	  
	  exit(0);
	}
      else if (strcmp(argv[1], "-nomusic") == 0)
	{
	  no_music = 1;
	  
	  if (argc == 3)
	    strcpy(server, argv[2]);
	}
      else
	{
	  /* Must be a server specification: */
	  
	  strcpy(server, argv[1]);
	}
    }
  else
    {
      /* Oops!  Usage! */
      
      usage();
    }
  
  
  /* Setup: */
  
  printf("Connecting to server \"%s\"\n", server);
  setup(server);
  
  
  /* Wait for window to appear: */
  
  ready = 0;
  
  do
    {
      XFlush(display);
      
      if (XPending(display))
	{
	  XNextEvent(display, &event);
	  
	  if (event.type == Expose)
	    ready = 1;
	}
    }
  while (ready == 0);
  
  
  /* Get max level: */
  
  sprintf(datafile, "%s/.gemdropx", getenv("HOME"));
  
  fi = fopen(datafile, "r");
  if (fi != NULL)
    {
      fscanf(fi, "%d", &max_level);
      
      if (max_level < 10 || max_level > 20)
	{
	  fprintf(stderr, "gemdropx: %s corrupt!\n", datafile);
	  max_level = 10;
	}
      
      fclose(fi);
    }
  else
    max_level = 10;
  
  
  /* Main loop: */
  
  do
    {
      game_playing = 0;
      quit = title();
      
#ifdef SOUND
  if (no_music == 0)
    Mix_HaltMusic();
#endif

      if (quit == NO)
	{
	  game_playing = 1;
	  play();
	}
    }
  while (quit == NO);
  
  
  /* Save max. level: */
  
  fi = fopen(datafile, "w");
  
  if (fi != NULL)
    {
      fprintf(fi, "%d\n", max_level);
      fclose(fi);
    }
  else
    perror(datafile);
  
  quitapp();
  
  return(0);
}
