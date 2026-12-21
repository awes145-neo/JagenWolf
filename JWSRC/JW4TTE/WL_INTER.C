// WL_INTER.C

#include "WL_DEF.H"
#pragma hdrstop


//==========================================================================

/*
==================
=
= CLearSplitVWB
=
==================
*/

void ClearSplitVWB (void)
{
	memset (update,0,sizeof(update));
	WindowX = 0;
	WindowY = 0;
	WindowW = 320;
	WindowH = 160;
}


//==========================================================================

#ifdef SPEAR
#ifndef SPEARDEMO
////////////////////////////////////////////////////////
//
// End of Spear of Destiny
//
////////////////////////////////////////////////////////

void EndScreen (int palette, int screen)
{
	CA_CacheScreen (screen);
	VW_UpdateScreen ();
	CA_CacheGrChunk (palette);
	VL_FadeIn(0,255,grsegs[palette],30);
	UNCACHEGRCHUNK (palette);
	IN_ClearKeysDown ();
	IN_Ack ();
	VW_FadeOut ();
}


void EndSpear(void)
{
	EndScreen (END1PALETTE, ENDSCREEN11PIC);

	CA_CacheScreen (ENDSCREEN3PIC);
	VW_UpdateScreen ();
	CA_CacheGrChunk (END3PALETTE);
	VL_FadeIn(0,255,grsegs[END3PALETTE],30);
	UNCACHEGRCHUNK (END3PALETTE);
	fontnumber = 0;
	fontcolor = 0xd0;
	WindowX = 0;
	WindowW = 320;
	PrintX = 0;
	PrintY = 180;
	US_CPrint (STR_ENDGAME1"\n");
	US_CPrint (STR_ENDGAME2);
	VW_UpdateScreen ();
	IN_StartAck ();
	TimeCount = 0;
	while (!IN_CheckAck () && TimeCount < 700);

	PrintX = 0;
	PrintY = 180;
	VWB_Bar(0,180,320,20,0);
	US_CPrint (STR_ENDGAME3"\n");
	US_CPrint (STR_ENDGAME4);
	VW_UpdateScreen ();
	IN_StartAck ();
	TimeCount = 0;
	while (!IN_CheckAck () && TimeCount < 700);

	VW_FadeOut ();

	EndScreen (END4PALETTE, ENDSCREEN4PIC);
	EndScreen (END5PALETTE, ENDSCREEN5PIC);
	EndScreen (END6PALETTE, ENDSCREEN6PIC);
	EndScreen (END7PALETTE, ENDSCREEN7PIC);
	EndScreen (END8PALETTE, ENDSCREEN8PIC);
	EndScreen (END9PALETTE, ENDSCREEN9PIC);

	EndScreen (END2PALETTE, ENDSCREEN12PIC);

	MainMenu[savegame].active = 0;
}
#endif
#endif

//==========================================================================

//==========================================================================

#ifndef JAPAN

// ball stuff

#define BALLX		160			// middle of the screen
#define BALLY		94
#define BALLRX		100			// radius. something we all learned in MS
#define BALLRY		84			// rows
#define BALLFPS		60			// fps
#define BALLSTART	8			// pic start
#define BALLUSTEP	3			// tx it moves across
#define BALLVSTEP	2			// tx it moves down
#define BALLTIME	(TickBase*10)
#define BALLTEX		(128*128)

#define BALLTEXTX	((320-(sizeof(STR_COPYRIGHT1)-1)*8)/2)
#define BALLTEXTY	178
#define BALLTEXTCOLOR	15

memptr		ballseg;			// pic
unsigned	ballrow[BALLRY];	// offset
int			balllen[BALLRY];	// pixels

static	unsigned	bl_src,bl_dst,bl_cnt,bl_up,bl_base,bl_seg;


/*
==================
=
= BallSetup
=
==================
*/

boolean BallSetup (void)
{
	byte		far *ball,far *pic;
	unsigned	far *dest;
	int			i,x,y,du,dv;
	unsigned	size;
	double		fx,fy,r,k;

	// determines pixels in 1/4 rows

	size = BALLTEX;
	for (y = 0;y < BALLRY;y++)
	{
		fy = (y+0.5)*BALLRX/BALLRY;
		for (x = 0;(x+0.5)*(x+0.5)+fy*fy < (double)BALLRX*BALLRX;x++)
			;
		balllen[y] = x;
		ballrow[y] = size;
		size += x*2;
	}

	MM_BombOnError (false);
	MM_GetPtr (&ballseg,size);
	MM_BombOnError (true);
	if (mmerror)
	{
		mmerror = false;
		return false;
	}
	MM_SetLock (&ballseg,true);
	ball = (byte far *)ballseg;

	// copy out of 4 planes
	CA_CacheGrChunk (PG13PIC);
	pic = (byte far *)grsegs[PG13PIC];
	for (i = 0;i < 4;i++)
		for (y = 0;y < 128;y++)
			for (x = 0;x < 32;x++)
				ball[y*128+x*4+i] = *pic++;
	UNCACHEGRCHUNK (PG13PIC);

	for (y = 0;y < BALLRY;y++)
	{
		fy = (y+0.5)*BALLRX/BALLRY;
		dest = (unsigned far *)(ball + ballrow[y]);
		for (x = 0;x < balllen[y];x++)
		{
			fx = x+0.5;
			r = sqrt(fx*fx+fy*fy);
			k = asin(r/BALLRX)*128.0/PI/r;
			du = fx*k;
			dv = fy*k;
			*dest++ = dv*256+du;
		}
	}

	return true;
}


/*
==================
=
= BallDraw
=
==================
*/

void BallDraw (unsigned base)
{
	int			y,x0,len,plane;
	unsigned	row;
	byte		mask;

	bl_base = base;
	bl_seg = (unsigned)ballseg;

	for (plane = 0;plane < 4;plane++)
	{
		mask = 1<<plane;
		VGAMAPMASK(mask);

		for (y = 0;y < BALLRY;y++)
		{
			len = balllen[y];
			row = bufferofs + ylookup[BALLY+y];
			bl_up = (y*2+1)*SCREENBWIDE;

			x0 = (plane-BALLX)&3;
			if (x0 < len)
			{
				bl_cnt = (len-x0+3)>>2;
				bl_src = ballrow[y] + x0*2;
				bl_dst = row + ((BALLX+x0)>>2);

asm	push	si
asm	push	di
asm	push	bp
asm	push	ds
asm	mov	es,[screenseg]
asm	mov	si,[bl_src]
asm	mov	di,[bl_dst]
asm	mov	cx,[bl_cnt]
asm	mov	dx,[bl_up]
asm	mov	bp,[bl_base]
asm	mov	ds,[bl_seg]

bright:
asm	mov	ax,[si]
asm	mov	bx,bp
asm	add	bx,ax
asm	and	bx,0x7f7f
asm	shl	bl,1
asm	shr	bx,1
asm	mov	bl,[bx]
asm	mov	es:[di],bl
asm	mov	bx,bp
asm	sub	bx,ax
asm	xor	ah,ah
asm	add	bx,ax
asm	add	bx,ax
asm	and	bx,0x7f7f
asm	shl	bl,1
asm	shr	bx,1
asm	mov	bl,[bx]
asm	sub	di,dx
asm	mov	es:[di],bl
asm	add	di,dx
asm	add	si,8
asm	inc	di
asm	loop	bright

asm	pop	ds
asm	pop	bp
asm	pop	di
asm	pop	si
			}
			x0 = (BALLX-1-plane)&3;
			if (x0 < len)
			{
				bl_cnt = (len-x0+3)>>2;
				bl_src = ballrow[y] + x0*2;
				bl_dst = row + ((BALLX-1-x0)>>2);

asm	push	si
asm	push	di
asm	push	bp
asm	push	ds
asm	mov	es,[screenseg]
asm	mov	si,[bl_src]
asm	mov	di,[bl_dst]
asm	mov	cx,[bl_cnt]
asm	mov	dx,[bl_up]
asm	mov	bp,[bl_base]
asm	mov	ds,[bl_seg]

bleft:
asm	mov	ax,[si]
asm	mov	bx,bp
asm	sub	bx,ax
asm	and	bx,0x7f7f
asm	shl	bl,1
asm	shr	bx,1
asm	mov	bl,[bx]
asm	sub	di,dx
asm	mov	es:[di],bl
asm	add	di,dx
asm	mov	bx,bp
asm	add	bx,ax
asm	xor	ah,ah
asm	sub	bx,ax
asm	sub	bx,ax
asm	and	bx,0x7f7f
asm	shl	bl,1
asm	shr	bx,1
asm	mov	bl,[bx]
asm	mov	es:[di],bl
asm	add	si,8
asm	dec	di
asm	loop	bleft

asm	pop	ds
asm	pop	bp
asm	pop	di
asm	pop	si
			}
		}
	}

	VGAMAPMASK(15);
}


/*
==================
=
= BallPrint
=
==================
*/

void BallPrint (char *string,int x,int y)
{
	char	letter[2];
	word	width,height;

	letter[1] = 0;
	py = y;
	while (*string)
	{
		letter[0] = *string++;
		if (letter[0] != ' ')
		{
			VW_MeasurePropString (letter,&width,&height);
			px = x + (9-(int)width)/2;
			VWB_DrawPropString (letter);
		}
		x += 8;
	}
}


/*
==================
=
= DrawCopyright
=
==================
*/

void DrawCopyright (void)
{
	CA_CacheGrChunk (STARTFONT);
	fontnumber = 0;
	SETFONTCOLOR (BALLTEXTCOLOR,0);
	BallPrint (STR_COPYRIGHT1,BALLTEXTX,BALLTEXTY);
	BallPrint (STR_COPYRIGHT2,BALLTEXTX,BALLTEXTY+10);
}


/*
==================
=
= PG13
=
==================
*/

void PG13 (void)
{
	unsigned	oldbuffer,olddisplay;
	long		start,frame;

	VW_FadeOut();

	if (!BallSetup ())
		return;

	oldbuffer = bufferofs;
	olddisplay = displayofs;

	bufferofs = PAGE1START;
	VL_Bar (0,0,320,200,0);
	bufferofs = PAGE2START;
	VL_Bar (0,0,320,200,0);
	bufferofs = PAGE3START;
	VL_Bar (0,0,320,200,0);

	for (bufferofs = PAGE1START;bufferofs <= PAGE3START;bufferofs += SCREENSIZE)
		DrawCopyright ();

	bufferofs = PAGE1START;

	BallDraw (BALLSTART*256+BALLSTART);
	displayofs = bufferofs;
	VW_SetCRTC (displayofs);
	VW_WaitVBL (1);
	VW_FadeIn();

	IN_StartAck ();
	start = TimeCount;
	while (TimeCount-start < BALLTIME && !IN_CheckAck ())
	{
		frame = (TimeCount-start)*BALLFPS/TickBase;
		bufferofs += SCREENSIZE;
		if (bufferofs > PAGE3START)
			bufferofs = PAGE1START;
		BallDraw ((unsigned)(((BALLSTART+frame*BALLVSTEP)&127)*256
			+ ((BALLSTART+frame*BALLUSTEP)&127)));

		displayofs = bufferofs;
		VW_SetCRTC (displayofs);
		VW_WaitVBL (1);
	}

	VW_FadeOut ();

	bufferofs = oldbuffer;
	displayofs = olddisplay;
	VW_SetScreen (displayofs,0);

	MM_FreePtr (&ballseg);
}
#endif


//==========================================================================

void Write(int x,int y,char *string)
{
 int alpha[]={L_NUM0PIC,L_NUM1PIC,L_NUM2PIC,L_NUM3PIC,L_NUM4PIC,L_NUM5PIC,
	L_NUM6PIC,L_NUM7PIC,L_NUM8PIC,L_NUM9PIC,L_COLONPIC,0,0,0,0,0,0,L_APIC,L_BPIC,
	L_CPIC,L_DPIC,L_EPIC,L_FPIC,L_GPIC,L_HPIC,L_IPIC,L_JPIC,L_KPIC,
	L_LPIC,L_MPIC,L_NPIC,L_OPIC,L_PPIC,L_QPIC,L_RPIC,L_SPIC,L_TPIC,
	L_UPIC,L_VPIC,L_WPIC,L_XPIC,L_YPIC,L_ZPIC};

 int i,ox,nx,ny;
 char ch;


 ox=nx=x*8;
 ny=y*8;
 for (i=0;i<strlen(string);i++)
   if (string[i]=='\n')
   {
	nx=ox;
	ny+=16;
   }
   else
   {
	ch=string[i];
	if (ch>='a')
	  ch-=('a'-'A');
	ch-='0';

	switch(string[i])
	{
	 case '!':
	   VWB_DrawPic(nx,ny,L_EXPOINTPIC);
	   nx+=8;
	   continue;

	 case '\'':
	   VWB_DrawPic(nx,ny,L_APOSTROPHEPIC);
	   nx+=8;
	   continue;

	 case ' ': break;
	 case 0x3a:	// ':'

	   VWB_DrawPic(nx,ny,L_COLONPIC);
	   nx+=8;
	   continue;

	 case '%':
	   VWB_DrawPic(nx,ny,L_PERCENTPIC);
	   break;

	 default:
	   VWB_DrawPic(nx,ny,alpha[ch]);
	}
	nx+=16;
   }
}


/*
=============================================================================

						JAGUAR INTERMISSION

=============================================================================
*/

#define JI_BJX			208	// x offset for bj's picture
#define JI_BJY			10	// y offset for bj's picture
#define JI_WORDX		20	// x offset for words
#define JI_NUMX			130 // x off for nums
#define JI_TIMEX		100 // x time offset
#define JI_RATIOX		214 // x ratio offset
#define JI_MISSIONY		10 // y mission offset
#define JI_FLOORY		30 // y floor offset
#define JI_TIMEY		60 // y time offset
#define JI_PARY			80 // y par offset
#define JI_ENEMYY		110 // y enemy offset
#define JI_TREASUREY	130 // y tres offset
#define JI_SECRETY		150 // y secret offset
#define JI_PERFECTX		110 // x perfect offset
#define JI_PERFECTY		178 // y perfect offset
#define JI_BJTICS		35 // bj breathing tics

#define JI_SOLID		256 // solid color
#define JI_TRANS		255 // transparent color
#define JI_DrawPic(x,y,c)	JI_DrawPicT(x,y,c,JI_TRANS)

int	ji_pics[] = {I_MISSIONPIC,I_FLOORPIC,I_TIMEPIC,I_PARPIC,
				 I_ENEMYPIC,I_TREASUREPIC,I_SECRETPIC,I_PERFECTPIC};
#define JI_NUMPICS	(sizeof(ji_pics)/sizeof(ji_pics[0]))


unsigned	ji_backpage;
int			ji_bjframe;


/*
==================
=
= JI_DrawPic
=
==================
*/

void JI_DrawPicT (int x, int y, int chunknum, int trans)
{
	int			picnum = chunknum - STARTPICS;
	int			width,height,wide,plane,py,i;
	byte		far *source,far *screen;
	byte		mask;

	width = pictable[picnum].width;
	height = pictable[picnum].height;
	if (y >= 200 || y+height <= 0)
		return;
	VW_MarkUpdateBlock (x,y < 0 ? 0 : y,x+width-1,y+height > 200 ? 199 : y+height-1);

	source = grsegs[chunknum];
	wide = width>>2;

	for (plane=0;plane<4;plane++)
	{
		mask = 1<<((x+plane)&3);
		VGAMAPMASK(mask);

		for (py=0;py<height;py++,source+=wide)
		{
			if (y+py < 0 || y+py >= 200)		// off the top or bottom
				continue;
			screen = MK_FP(SCREENSEG,bufferofs+ylookup[y+py]+((x+plane)>>2));
			for (i=0;i<wide;i++)
				if (source[i] != trans)
					screen[i] = source[i];
		}
	}

	VGAMAPMASK(15);
}


/*
==================
=
= JI_Erase
=
==================
*/

void JI_Erase (int x, int y, int width, int height)
{
	unsigned	start,end,offset;

	if (y < 0)
	{
		height += y;
		y = 0;
	}
	if (y+height > 200)
		height = 200-y;
	if (height <= 0)
		return;

	start = x>>2;
	end = (x+width-1)>>2;
	offset = ylookup[y]+start;

	VL_ScreenToScreen (ji_backpage+offset,bufferofs+offset,end-start+1,height);
	VW_MarkUpdateBlock (start*4,y,end*4+3,y+height-1);
}


/*
==================
=
= JI_Frame
=
==================
*/

boolean JI_Frame (void)
{
	int	frame;

	if (ji_bjframe != 2)
	{
		frame = (int)((TimeCount/JI_BJTICS)&1);
		if (frame != ji_bjframe)
		{
			ji_bjframe = frame;
			JI_DrawPicT (JI_BJX,JI_BJY,frame ? L_GUY2PIC : L_GUYPIC,JI_SOLID);
		}
	}

	VW_UpdateScreen ();
	return IN_CheckAck ();
}


/*
==================
=
= JI_DrawNumber
=
= Draws a mission or floor number
=
==================
*/

void JI_DrawNumber (int x, int y, int number)
{
	if (number >= 10)
	{
		JI_DrawPic (x,y,L_NUM0PIC+(number/10)%10);
		x += 16;
	}
	JI_DrawPic (x,y,L_NUM0PIC+number%10);
}


/*
==================
=
= JI_DrawTime
=
==================
*/

void JI_DrawTime (int y, long seconds)
{
	int	min,sec;

	if (seconds > 99*60+59)
		seconds = 99*60+59;
	min = (int)(seconds/60);
	sec = (int)(seconds%60);

	JI_DrawPic (JI_TIMEX,y,L_NUM0PIC+min/10);
	JI_DrawPic (JI_TIMEX+16,y,L_NUM0PIC+min%10);
	JI_DrawPic (JI_TIMEX+32,y,L_COLONPIC);
	JI_DrawPic (JI_TIMEX+44,y,L_NUM0PIC+sec/10);
	JI_DrawPic (JI_TIMEX+60,y,L_NUM0PIC+sec%10);
}


/*
==================
=
= JI_DrawRatio
=
==================
*/

void JI_DrawRatio (int y, int ratio)
{
	JI_Erase (JI_RATIOX,y,64,16);

	if (ratio/100)
		JI_DrawPic (JI_RATIOX,y,L_NUM0PIC+ratio/100);
	if (ratio/100 || (ratio/10)%10)
		JI_DrawPic (JI_RATIOX+16,y,L_NUM0PIC+(ratio/10)%10);
	JI_DrawPic (JI_RATIOX+32,y,L_NUM0PIC+ratio%10);
	JI_DrawPic (JI_RATIOX+48,y,L_PERCENTPIC);
}


/*
==================
=
= JI_CountRatio
=
==================
*/

boolean JI_CountRatio (int y, int ratio)
{
	long	start;
	int		shown,step;

	start = TimeCount;
	shown = -1;
	do
	{
		step = (int)((TimeCount-start)*6/7);
		if (step > ratio)
			step = ratio;
		if (step != shown)
		{
			JI_DrawRatio (y,step);
			shown = step;
		}
		if (JI_Frame ())
			return true;
	} while (shown < ratio);

	return false;
}


/*
==================
=
= JI_Slide
=
==================
*/

boolean JI_Slide (int pic, int from, int to, int speed, int number)
{
	int		width,y,lasty,moved;

	width = pictable[pic-STARTPICS].width;
	if (number)
		width = JI_NUMX+32-JI_WORDX;		// the number moves

	TimeCount = 0;
	lasty = from;
	JI_DrawPic (JI_WORDX,from,pic);
	if (number)
		JI_DrawNumber (JI_NUMX,from,number);

	do
	{
		moved = (int)(TimeCount*6/7)*speed;
		if (from < to)
			y = from+moved > to ? to : from+moved;
		else
			y = from-moved < to ? to : from-moved;

		if (y != lasty)
		{
			JI_Erase (JI_WORDX,lasty,width,16);
			JI_DrawPic (JI_WORDX,y,pic);
			if (number)
				JI_DrawNumber (JI_NUMX,y,number);
			lasty = y;
		}

		if (JI_Frame ())
			return true;
	} while (y != to);

	return false;
}


/*
==================
=
= JI_Ratio
=
==================
*/

boolean JI_Ratio (int y, int pic, int ratio)
{
	if (JI_Slide (pic,200,y,2,0))
		return true;
	SD_PlaySound (BONUS1SND);
	if (JI_CountRatio (y,ratio))
		return true;
	SD_PlaySound (BONUS1SND);
	return false;
}

#define JI_MISSION	(gamestate.episode+1)
#define JI_FLOOR	(gamestate.mapon+1)

int JI_MapMission (void)		// for the automap
{
	return JI_MISSION;
}

int JI_MapFloor (void)
{
	return JI_FLOOR;
}

#define JI_RATIOMAPS	8		// maps that count toward the end ratios


/*
==================
=
= LevelCompleted
=
= Entered with the screen faded out
= Still in split screen mode with the status bar
=
= Exit with the screen faded out
=
==================
*/

#ifndef SPEAR
LRstruct LevelRatios[8];
#else
LRstruct LevelRatios[20];
#endif

void LevelCompleted (void)
{
	#define VBLWAIT	30
	#define PAR_AMOUNT	500
	#define PERCENT100AMT	10000
	typedef struct {
			float time;
			char timestr[6];
			} times;

	int		i,kr,sr,tr,mission,floornum;
	unsigned	temp;
	long	sec,par;
	times parTimes[]=
	{
#ifndef SPEAR
	 //
	 // Episode One Par Times
	 //
	 {1.5,	"01:30"},
	 {2,	"02:00"},
	 {2,	"02:00"},
	 {3.5,	"03:30"},
	 {3,	"03:00"},
	 {3,	"03:00"},
	 {2.5,	"02:30"},
	 {2.5,	"02:30"},
	 {0,	"??:??"},	// Boss level
	 {0,	"??:??"},	// Secret level

	 //
	 // Episode Two Par Times
	 //
	 {1.5,	"01:30"},
	 {3.5,	"03:30"},
	 {3,	"03:00"},
	 {2,	"02:00"},
	 {4,	"04:00"},
	 {6,	"06:00"},
	 {1,	"01:00"},
	 {3,	"03:00"},
	 {0,	"??:??"},
	 {0,	"??:??"},

	 //
	 // Episode Three Par Times
	 //
	 {1.5,	"01:30"},
	 {1.5,	"01:30"},
	 {2.5,	"02:30"},
	 {2.5,	"02:30"},
	 {3.5,	"03:30"},
	 {2.5,	"02:30"},
	 {2,	"02:00"},
	 {6,	"06:00"},
	 {0,	"??:??"},
	 {0,	"??:??"},

	 //
	 // Episode Four Par Times
	 //
	 {2,	"02:00"},
	 {2,	"02:00"},
	 {1.5,	"01:30"},
	 {1,	"01:00"},
	 {4.5,	"04:30"},
	 {3.5,	"03:30"},
	 {2,	"02:00"},
	 {4.5,	"04:30"},
	 {0,	"??:??"},
	 {0,	"??:??"},

	 //
	 // Episode Five Par Times
	 //
	 {2.5,	"02:30"},
	 {1.5,	"01:30"},
	 {2.5,	"02:30"},
	 {2.5,	"02:30"},
	 {4,	"04:00"},
	 {3,	"03:00"},
	 {4.5,	"04:30"},
	 {3.5,	"03:30"},
	 {0,	"??:??"},
	 {0,	"??:??"},

	 //
	 // Episode Six Par Times
	 //
	 {6.5,	"06:30"},
	 {4,	"04:00"},
	 {4.5,	"04:30"},
	 {6,	"06:00"},
	 {5,	"05:00"},
	 {5.5,	"05:30"},
	 {5.5,	"05:30"},
	 {8.5,	"08:30"},
	 {0,	"??:??"},
	 {0,	"??:??"}
#else
	 //
	 // SPEAR OF DESTINY TIMES
	 //
	 {1.5,	"01:30"},
	 {3.5,	"03:30"},
	 {2.75,	"02:45"},
	 {3.5,	"03:30"},
	 {0,	"??:??"},	// Boss 1
	 {4.5,	"04:30"},
	 {3.25,	"03:15"},
	 {2.75,	"02:45"},
	 {4.75,	"04:45"},
	 {0,	"??:??"},	// Boss 2
	 {6.5,	"06:30"},
	 {4.5,	"04:30"},
	 {2.75,	"02:45"},
	 {4.5,	"04:30"},
	 {6,	"06:00"},
	 {0,	"??:??"},	// Boss 3
	 {6,	"06:00"},
	 {0,	"??:??"},	// Boss 4
	 {0,	"??:??"},	// Secret level 1
	 {0,	"??:??"},	// Secret level 2
#endif
	};



	CacheLump(LEVELEND_LUMP_START,LEVELEND_LUMP_END);
	for (i=0;i<JI_NUMPICS;i++)
		CA_CacheGrChunk (ji_pics[i]);
	ClearSplitVWB ();			// set up for double buffering in split screen
	StartCPMusic(ENDLEVEL_MUS);

	IN_ClearKeysDown();
	IN_StartAck();

//
// figure everything out beforehand
//
	kr = sr = tr = 100;			// nothing to count is 100%
	if (gamestate.killtotal)
		kr=(gamestate.killcount*100)/gamestate.killtotal;
	if (gamestate.secrettotal)
		sr=(gamestate.secretcount*100)/gamestate.secrettotal;
	if (gamestate.treasuretotal)
		tr=(gamestate.treasurecount*100)/gamestate.treasuretotal;

	sec = gamestate.TimeCount/70;
	if (sec > 99*60+59)
		sec = 99*60+59;
	par = (long)(parTimes[gamestate.episode*10+mapon].time*60);
	mission = JI_MISSION;
	floornum = JI_FLOOR;

//
// copy to the screen with the background in a page
//
	ji_backpage = screenloc[0];
	for (i=0;i<3;i++)
		if (screenloc[i] != bufferofs && screenloc[i] != displayofs)
			ji_backpage = screenloc[i];

	temp = bufferofs;
	bufferofs = ji_backpage;
	CA_CacheScreen (I_BACKGROUNDPIC);
	bufferofs = temp;
	VL_ScreenToScreen (ji_backpage,bufferofs,SCREENBWIDE,200);
	VW_MarkUpdateBlock (0,0,319,199);

	ji_bjframe = 0;
	JI_DrawPicT (JI_BJX,JI_BJY,L_GUYPIC,JI_SOLID);
	VW_UpdateScreen ();
	VW_FadeIn ();

//
// the tally
//
	if (floornum)
	{
		if (JI_Slide (I_FLOORPIC,0,JI_FLOORY,1,floornum))
			goto done;
		SD_PlaySound (BONUS1SND);
	}

	if (JI_Slide (I_MISSIONPIC,0,JI_MISSIONY,1,mission))
		goto done;
	SD_PlaySound (BONUS1SND);

	JI_DrawPic (JI_WORDX,JI_TIMEY,I_TIMEPIC);
	JI_DrawTime (JI_TIMEY,sec);
	if (par)
	{
		JI_DrawPic (JI_WORDX,JI_PARY,I_PARPIC);
		JI_DrawTime (JI_PARY,par);
	}
	if (JI_Frame ())
		goto done;
	SD_PlaySound (BONUS1SND);

	if (gamestate.killtotal && JI_Ratio (JI_ENEMYY,I_ENEMYPIC,kr))
		goto done;
	if (gamestate.treasuretotal && JI_Ratio (JI_TREASUREY,I_TREASUREPIC,tr))
		goto done;
	if (gamestate.secrettotal && JI_Ratio (JI_SECRETY,I_SECRETPIC,sr))
		goto done;

done:
	VL_ScreenToScreen (ji_backpage,bufferofs,SCREENBWIDE,200);
	VW_MarkUpdateBlock (0,0,319,199);
	JI_DrawPicT (JI_BJX,JI_BJY,ji_bjframe == 1 ? L_GUY2PIC : L_GUYPIC,JI_SOLID);

	if (floornum)
	{
		JI_DrawPic (JI_WORDX,JI_FLOORY,I_FLOORPIC);
		JI_DrawNumber (JI_NUMX,JI_FLOORY,floornum);
	}
	JI_DrawPic (JI_WORDX,JI_MISSIONY,I_MISSIONPIC);
	JI_DrawNumber (JI_NUMX,JI_MISSIONY,mission);
	JI_DrawPic (JI_WORDX,JI_TIMEY,I_TIMEPIC);
	JI_DrawTime (JI_TIMEY,sec);
	if (par)
	{
		JI_DrawPic (JI_WORDX,JI_PARY,I_PARPIC);
		JI_DrawTime (JI_PARY,par);
	}
	if (gamestate.killtotal)
	{
		JI_DrawPic (JI_WORDX,JI_ENEMYY,I_ENEMYPIC);
		JI_DrawRatio (JI_ENEMYY,kr);
	}
	if (gamestate.treasuretotal)
	{
		JI_DrawPic (JI_WORDX,JI_TREASUREY,I_TREASUREPIC);
		JI_DrawRatio (JI_TREASUREY,tr);
	}
	if (gamestate.secrettotal)
	{
		JI_DrawPic (JI_WORDX,JI_SECRETY,I_SECRETPIC);
		JI_DrawRatio (JI_SECRETY,sr);
	}

	if (kr == 100 && sr == 100 && tr == 100)
	{
		ji_bjframe = 2;
		JI_DrawPic (JI_PERFECTX,JI_PERFECTY,I_PERFECTPIC);
		JI_DrawPicT (JI_BJX,JI_BJY,L_BJWINSPIC,JI_SOLID);
	}
	VW_UpdateScreen ();

	for (i=0;i<JI_NUMPICS;i++)
		UNCACHEGRCHUNK (ji_pics[i]);

//
// save ratio information for the endgame
//
	if (mapon < JI_RATIOMAPS)
	{
		LevelRatios[mapon].kill=kr;
		LevelRatios[mapon].secret=sr;
		LevelRatios[mapon].treasure=tr;
		LevelRatios[mapon].time=sec;
	}

	TimeCount=0;
	IN_StartAck();
	while(!JI_Frame())
		;

//
// done
//
#ifdef SPEARDEMO
	if (gamestate.mapon == 1)
	{
		SD_PlaySound (BONUS1UPSND);

		CA_CacheGrChunk (STARTFONT+1);
		Message ("This concludes your demo\n"
				 "of Spear of Destiny! Now,\n"
				 "go to your local software\n"
				 "store and buy it!");
		UNCACHEGRCHUNK (STARTFONT+1);

		IN_ClearKeysDown();
		IN_Ack();
	}
#endif

#ifdef JAPDEMO
	if (gamestate.mapon == 3)
	{
		SD_PlaySound (BONUS1UPSND);

		CA_CacheGrChunk (STARTFONT+1);
		Message ("This concludes your demo\n"
				 "of Wolfenstein 3-D! Now,\n"
				 "go to your local software\n"
				 "store and buy it!");
		UNCACHEGRCHUNK (STARTFONT+1);

		IN_ClearKeysDown();
		IN_Ack();
	}
#endif

	#ifndef SPEAR
	if (Keyboard[sc_P] && MS_CheckParm("goobers"))
		PicturePause();
	#endif

	VW_FadeOut ();
	temp = bufferofs;
	for (i=0;i<3;i++)
	{
		bufferofs = screenloc[i];
	}
	bufferofs = temp;

	UnCacheLump(LEVELEND_LUMP_START,LEVELEND_LUMP_END);
}



//==========================================================================


/*
=================
=
= PreloadGraphics
=
= Fill the cache up
=
=================
*/

boolean PreloadUpdate(unsigned current, unsigned total)
{
	unsigned w = WindowW - 10;


	VWB_Bar(WindowX + 5,WindowY + WindowH - 3,w,2,BLACK);
	w = ((long)w * current) / total;
	if (w)
	{
	 VWB_Bar(WindowX + 5,WindowY + WindowH - 3,w,2,0x7a); //SECONDCOLOR);
	 VWB_Bar(WindowX + 5,WindowY + WindowH - 3,w-1,1,0x79);

	}
	VW_UpdateScreen();
//	if (LastScan == sc_Escape)
//	{
//		IN_ClearKeysDown();
//		return(true);
//	}
//	else
		return(false);
}

void PreloadGraphics(void)
{
	ClearSplitVWB ();			// set up for double buffering in split screen

	VWB_Bar (0,0,320,200-STATUSLINES,0);

	LatchDrawPic (20-14,80-3*8,GETPSYCHEDPIC);

	WindowX = 160-14*8;
	WindowY = 80-3*8;
	WindowW = 28*8;
	WindowH = 48;
	VW_UpdateScreen();
	VW_FadeIn ();

	PM_Preload (PreloadUpdate);
	IN_UserInput (70);
	VW_FadeOut ();

	VW_UpdateScreen ();
}


//==========================================================================

/*
==================
=
= DrawHighScores
=
==================
*/

void	DrawHighScores(void)
{
	char		buffer[16],*str,buffer1[5];
	word		i,w,h;
	HighScore	*s;


	MM_SortMem ();

#ifndef SPEAR
//	CA_CacheGrChunk (C_CODEPIC);
	CA_CacheGrChunk (HIGHSCORESPIC);
	CA_CacheGrChunk (STARTFONT);
	CA_CacheGrChunk (C_LEVELPIC);
	CA_CacheGrChunk (C_SCOREPIC);
	CA_CacheGrChunk (C_NAMEPIC);

	ClearMScreen();

	DrawMenuTitle(HIGHSCORESPIC);
	UNCACHEGRCHUNK (HIGHSCORESPIC);

	VWB_DrawPic(4*8,68,C_NAMEPIC);
	VWB_DrawPic(20*8,68,C_LEVELPIC);
	VWB_DrawPic(28*8,68,C_SCOREPIC);
#ifndef UPLOAD
//	VWB_DrawPic(35*8,68,C_CODEPIC);
#endif
	fontnumber=0;

#else
	CacheLump (BACKDROP_LUMP_START,BACKDROP_LUMP_END);
	ClearMScreen();
	UnCacheLump (BACKDROP_LUMP_START,BACKDROP_LUMP_END);

	CacheLump (HIGHSCORES_LUMP_START,HIGHSCORES_LUMP_END);
	CA_CacheGrChunk (STARTFONT+1);
	VWB_DrawPic (0,0,HIGHSCORESPIC);

	fontnumber = 1;
#endif


#ifndef SPEAR
	SETFONTCOLOR(15,0x29);
#else
	SETFONTCOLOR(HIGHLIGHT,0x29);
#endif

	for (i = 0,s = Scores;i < MaxScores;i++,s++)
	{
		PrintY = 76 + (16 * i);

		//
		// name
		//
#ifndef SPEAR
		PrintX = 4*8;
#else
		PrintX = 16;
#endif
		US_Print(s->name);

		//
		// level
		//
		ultoa(s->completed,buffer,10);
#ifndef SPEAR
		for (str = buffer;*str;str++)
			*str = *str + (129 - '0');	// Used fixed-width numbers (129...)
		USL_MeasureString(buffer,&w,&h);
		PrintX = (22 * 8)-w;
#else
		USL_MeasureString(buffer,&w,&h);
		PrintX = 194 - w;
#endif

#ifndef UPLOAD
#ifndef SPEAR
		PrintX -= 6;
		itoa(s->episode+1,buffer1,10);
		US_Print("E");
		US_Print(buffer1);
		US_Print("/L");
#endif
#endif

#ifdef SPEAR
		if (s->completed == 21)
			VWB_DrawPic (PrintX+8,PrintY-1,C_WONSPEARPIC);
		else
#endif
		US_Print(buffer);

		//
		// score
		//
		ultoa(s->score,buffer,10);
#ifndef SPEAR
		for (str = buffer;*str;str++)
			*str = *str + (129 - '0');	// Used fixed-width numbers (129...)
		USL_MeasureString(buffer,&w,&h);
		PrintX = (34 * 8) - 8 - w;
#else
		USL_MeasureString(buffer,&w,&h);
		PrintX = 292 - w;
#endif
		US_Print(buffer);

	}

	VW_UpdateScreen ();

#ifdef SPEAR
	UnCacheLump (HIGHSCORES_LUMP_START,HIGHSCORES_LUMP_END);
	fontnumber = 0;
#endif
}

//===========================================================================


/*
=======================
=
= CheckHighScore
=
=======================
*/

void	CheckHighScore (long score,word other)
{
	word		i,j;
	int			n;
	HighScore	myscore;

	strcpy(myscore.name,"");
	myscore.score = score;
	myscore.episode = gamestate.episode;
	myscore.completed = other;

	for (i = 0,n = -1;i < MaxScores;i++)
	{
		if
		(
			(myscore.score > Scores[i].score)
		||	(
				(myscore.score == Scores[i].score)
			&& 	(myscore.completed > Scores[i].completed)
			)
		)
		{
			for (j = MaxScores;--j > i;)
				Scores[j] = Scores[j - 1];
			Scores[i] = myscore;
			n = i;
			break;
		}
	}

	DrawHighScores ();

	VW_FadeIn ();

	if (n != -1)
	{
	//
	// got a high score
	//
		PrintY = 76 + (16 * n);
#ifndef SPEAR
		PrintX = 4*8;
		backcolor = BORDCOLOR;
		fontcolor = 15;

		//
		// keep a clean copy of the screen in the spare page
		//
		for (i=0;i<3;i++)
			if (screenloc[i] != bufferofs && screenloc[i] != displayofs)
				US_LineBack = screenloc[i];
		VL_ScreenToScreen (bufferofs,US_LineBack,SCREENBWIDE,200);

		US_LineInput(PrintX,PrintY,Scores[n].name,nil,true,MaxHighName,100);
		US_LineBack = 0;
#else
		PrintX = 16;
		fontnumber = 1;
		VWB_Bar (PrintX-2,PrintY-2,145,15,0x9c);
		VW_UpdateScreen ();
		backcolor = 0x9c;
		fontcolor = 15;
		US_LineInput(PrintX,PrintY,Scores[n].name,nil,true,MaxHighName,130);
#endif
	}
	else
	{
		IN_ClearKeysDown ();
		IN_UserInput(500);
	}

}


#ifndef UPLOAD
#ifndef SPEAR
#ifndef JAPAN
////////////////////////////////////////////////////////
//
// NON-SHAREWARE NOTICE
//
////////////////////////////////////////////////////////
void NonShareware(void)
{
	VW_FadeOut();

	ClearMScreen();

	CA_CacheGrChunk(STARTFONT+1);
	fontnumber = 1;

	SETFONTCOLOR(READHCOLOR,BKGDCOLOR);
	PrintX=110;
	PrintY=15;

	#ifdef SPANISH
	US_Print("Atencion");
	#else
	US_Print("Attention");
	#endif

	SETFONTCOLOR(HIGHLIGHT,BKGDCOLOR);
	WindowX=PrintX=40;
	PrintY=60;
	#ifdef SPANISH
	US_Print("Este juego NO es gratis y\n");
	US_Print("NO es Shareware; favor de\n");
	US_Print("no distribuirlo.\n\n");
	#else
	US_Print("This game is NOT shareware.\n");
	US_Print("Please do not distribute it.\n");
	US_Print("Thanks.\n\n");
	#endif
	US_Print("        Id Software\n");

	VW_UpdateScreen ();
	VW_FadeIn();
	IN_Ack();
}
#endif
#endif
#endif

#ifdef SPEAR
#ifndef SPEARDEMO
////////////////////////////////////////////////////////
//
// COPY PROTECTION FOR FormGen
//
////////////////////////////////////////////////////////
char 	far CopyProFailedStrs[][100] = {
			STR_COPY1,
			STR_COPY2,

			STR_COPY3,
			STR_COPY4,

			STR_COPY5,
			STR_COPY6,

			STR_COPY7,
			STR_COPY8,

			STR_COPY9,
			"",

			STR_COPY10,
			STR_COPY11,

			STR_COPY12,
			"",

			STR_COPY13,
			"",

			STR_COPY14,
			""
			},

		far BackDoorStrs[5][16] = {
			"a spoon?",
			"bite me!",
			"joshua",
			"pelt",
#ifdef BETA
			"beta"
#else
			"snoops"
#endif
			},

		far GoodBoyStrs[10][40] = {
			"...is the CORRECT ANSWER!",
			"",

			"Consider yourself bitten, sir.",
			"",

			"Greetings Professor Falken, would you",
			"like to play Spear of Destiny?",

			"Do you have any gold spray paint?",
			"",

#ifdef BETA
			"Beta testing approved.",
#else
			"I wish I had a 21\" monitor...",
#endif
			""
			},

		far bossstrs[4][24] = {
			"DEATH KNIGHT",
			"BARNACLE WILHELM",
			"UBERMUTANTUBER MUTANT",
			"TRANS GROSSE"
			},

		far WordStr[5][20] = {
			"New Game",
			"Sound...F4",
			"Control...F6",
			"Change View...F5",
			"Quit...F10"},

		far	WordCorrect[5][2] = {"3","4","4","5","5"},

		far MemberStr[10][40] = {
			STR_COPY15,
			"",

			STR_COPY16,
			"",

			STR_COPY17,
			STR_COPY18,

			STR_COPY19,
			STR_COPY20,

			STR_COPY21,
			STR_COPY22},

		far MemberCorrect[5][24] = {
			"adrian carmack",
			"john carmackjohn romero",
			"tom hall",
			"jay wilbur",
			"kevin cloud"},

		far DosMessages[9][80] = {
			STR_NOPE1,
			STR_NOPE2,
			STR_NOPE3,
			STR_NOPE4,
			STR_NOPE5,
			STR_NOPE6,
			STR_NOPE7,
			STR_NOPE8,
			STR_NOPE9},

		far MiscTitle[4][20] = {
			"BLOOD TEST",
			"STRAIGHT-LACED",
			"QUITE SHAPELY",
			"I AM WHAT I AMMO"
			},

		far MiscStr[12][40] = {
			STR_MISC1,
			STR_MISC2,
			"",

			STR_MISC3,
			STR_MISC4,
			"",

			STR_MISC5,
			STR_MISC6,
			"",

			STR_MISC7,
			STR_MISC8,
			STR_MISC9
			},

		far MiscCorrect[4][5] = {"ss","8",STR_STAR,"45"};


int  BackDoor(char *s)
{
	int i;


	strlwr(s);

	for (i=0;i<5;i++)
		if (!_fstrcmp(s,BackDoorStrs[i]))
		{
			SETFONTCOLOR(14,15);
			fontnumber = 0;
			PrintY = 175;
			VWB_DrawPic (0,20*8,COPYPROTBOXPIC);
			US_CPrint(GoodBoyStrs[i*2]);
			US_CPrint(GoodBoyStrs[i*2+1]);
			VW_UpdateScreen();
			return 1;
		}

	return 0;
}


void CopyProtection(void)
{
#define TYPEBOX_Y		177
#define TYPEBOX_BKGD	0x9c
#define PRINTCOLOR		HIGHLIGHT

	int	i,match,whichboss,bossnum,try,whichline,enemypicked[4]={0,0,0,0},
		bosses[4] = { BOSSPIC1PIC,BOSSPIC2PIC,BOSSPIC3PIC,BOSSPIC4PIC },
		whichone,whichpicked[4]={0,0,0,0},quiztype,whichmem,
		memberpicked[5]={0,0,0,0,0},wordpicked[5]={0,0,0,0,0},whichword;

	char	inputbuffer[20],
			message[80];

	enum
	{
		debriefing,
		checkmanual,
		staffquiz,
		miscquiz,

		totaltypes
	};



	try = 0;
	VW_FadeOut();
	CA_CacheGrChunk(C_BACKDROPPIC);
	CacheLump(COPYPROT_LUMP_START,COPYPROT_LUMP_END);
	CA_CacheGrChunk(STARTFONT+1);
	CA_LoadAllSounds();
	StartCPMusic(COPYPRO_MUS);
	US_InitRndT(true);

	while (try<3)
	{
		fontnumber = 1;
		SETFONTCOLOR(PRINTCOLOR-2,15);
		VWB_DrawPic (0,0,C_BACKDROPPIC);
		VWB_DrawPic (0,0,COPYPROTTOPPIC);
		VWB_DrawPic (0,20*8,COPYPROTBOXPIC);
		WindowX = WindowY = 0;
		WindowW = 320;
		WindowH = 200;
		PrintY = 65;

		quiztype = US_RndT()%totaltypes;
		switch(quiztype)
		{
			//
			// BOSSES QUIZ
			//
			case debriefing:
				PrintX = 0;
				US_Print(STR_DEBRIEF);
				SETFONTCOLOR(PRINTCOLOR,15);

				while (enemypicked[whichboss = US_RndT()&3]);
				enemypicked[whichboss] = 1;
				bossnum = bosses[whichboss];
				VWB_DrawPic(128,60,bossnum);
				fontnumber = 0;
				PrintY = 130;
				US_CPrint(STR_ENEMY1"\n");
				US_CPrint(STR_ENEMY2"\n\n");

				VW_UpdateScreen();
				VW_FadeIn();

				PrintX = 100;
				fontcolor = 15;
				backcolor = TYPEBOX_BKGD;
				inputbuffer[0] = 0;
				PrintY = TYPEBOX_Y;
				fontnumber = 1;
				US_LineInput(PrintX,PrintY,inputbuffer,nil,true,20,100);

				match = 0;
				for (i=0;i<_fstrlen(bossstrs[whichboss]);i++)
					if (!_fstrnicmp(inputbuffer,bossstrs[whichboss]+i,strlen(inputbuffer)) &&
						strlen(inputbuffer)>3)
						match = 1;

				match += BackDoor(inputbuffer);
				break;

			//
			// MANUAL CHECK
			//
			case checkmanual:
				while (wordpicked[whichword = US_RndT()%5]);
				wordpicked[whichword] = 1;
				US_CPrint(STR_CHECKMAN);
				SETFONTCOLOR(PRINTCOLOR,15);
				PrintY += 25;
				US_CPrint(STR_MAN1);
				US_CPrint(STR_MAN2);
				_fstrcpy(message,STR_MAN3" \"");
				_fstrcat(message,WordStr[whichword]);
				_fstrcat(message,"\" "STR_MAN4);
				US_CPrint(message);
				VW_UpdateScreen();
				VW_FadeIn();

				PrintX = 146;
				fontcolor = 15;
				backcolor = TYPEBOX_BKGD;
				inputbuffer[0] = 0;
				PrintY = TYPEBOX_Y;
				US_LineInput(PrintX,PrintY,inputbuffer,nil,true,6,100);

				strlwr(inputbuffer);
				match = 1-(_fstrcmp(inputbuffer,WordCorrect[whichword])!=0);
				match += BackDoor(inputbuffer);
				break;

			//
			// STAFF QUIZ
			//
			case staffquiz:
				while (memberpicked[whichmem = US_RndT()%5]);
				memberpicked[whichmem] = 1;
				US_CPrint(STR_ID1);
				SETFONTCOLOR(PRINTCOLOR,15);
				PrintY += 25;
				US_CPrint(MemberStr[whichmem*2]);
				US_CPrint(MemberStr[whichmem*2+1]);
				VW_UpdateScreen();
				VW_FadeIn();

				PrintX = 100;
				fontcolor = 15;
				backcolor = TYPEBOX_BKGD;
				inputbuffer[0] = 0;
				PrintY = TYPEBOX_Y;
				US_LineInput(PrintX,PrintY,inputbuffer,nil,true,20,120);

				strlwr(inputbuffer);
				match = 0;
				for (i=0;i<_fstrlen(MemberCorrect[whichmem]);i++)
					if (!_fstrnicmp(inputbuffer,MemberCorrect[whichmem]+i,strlen(inputbuffer)) &&
						strlen(inputbuffer)>2)
							match = 1;
				match += BackDoor(inputbuffer);
				break;

			//
			// MISCELLANEOUS QUESTIONS
			//
			case miscquiz:
				while (whichpicked[whichone = US_RndT()&3]);
				whichpicked[whichone] = 1;
				US_CPrint(MiscTitle[whichone]);
				SETFONTCOLOR(PRINTCOLOR,15);
				PrintY += 25;
				US_CPrint(MiscStr[whichone*3]);
				US_CPrint(MiscStr[whichone*3+1]);
				US_CPrint(MiscStr[whichone*3+2]);
				VW_UpdateScreen();
				VW_FadeIn();

				PrintX = 146;
				fontcolor = 15;
				backcolor = TYPEBOX_BKGD;
				inputbuffer[0] = 0;
				PrintY = TYPEBOX_Y;
				US_LineInput(PrintX,PrintY,inputbuffer,nil,true,6,100);

				strlwr(inputbuffer);
				match = 1-(_fstrcmp(inputbuffer,MiscCorrect[whichone])!=0);
				match += BackDoor(inputbuffer);
				break;
			}

		//
		// IF NO MATCH, WE'VE GOT A (MINOR) PROBLEM!
		//

		if (!match)
		{
			whichline = 2*(US_RndT()%9);
			SETFONTCOLOR(14,15);
			fontnumber = 0;
			PrintY = 175;
			VWB_DrawPic (0,20*8,COPYPROTBOXPIC);
			US_CPrint(CopyProFailedStrs[whichline]);
			US_CPrint(CopyProFailedStrs[whichline+1]);

			VW_UpdateScreen();
			SD_PlaySound(NOWAYSND);
			IN_UserInput(TickBase*3);
			VW_FadeOut();
			try++;
		}
		else
		{
			int start;


			SD_PlaySound(BONUS1UPSND);
			SD_WaitSoundDone();
			UNCACHEGRCHUNK (STARTFONT+1);
			UNCACHEGRCHUNK (C_BACKDROPPIC);
			UnCacheLump (COPYPROT_LUMP_START,COPYPROT_LUMP_END);

			switch(SoundMode)
			{
				case sdm_Off: return;
				case sdm_PC: start = STARTPCSOUNDS; break;
				case sdm_AdLib: start = STARTADLIBSOUNDS;
			}

			for (i=0;i<NUMSOUNDS;i++,start++)
				MM_FreePtr ((memptr *)&audiosegs[start]);
			return;
		}
	}

	ClearMemory();
	ShutdownId();

	_fstrcpy(message,DosMessages[US_RndT()%9]);

	_AX = 3;
	geninterrupt(0x10);

	printf("%s\n",message);
	exit(1);
}

#endif // SPEARDEMO
#endif // SPEAR
//===========================================================================
