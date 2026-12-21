// WL_DRAW.C

#include "WL_DEF.H"
#include <DOS.H>
#pragma hdrstop

//#define DEBUGWALLS
//#define DEBUGTICS

/*
=============================================================================

						 LOCAL CONSTANTS

=============================================================================
*/

// the door is the last picture before the sprites
#define DOORWALL	(PMSpriteStart-18)

#define ACTORSIZE	0x4000

/*
=============================================================================

						 GLOBAL VARIABLES

=============================================================================
*/


#ifdef DEBUGWALLS
unsigned screenloc[3]= {0,0,0};
#else
unsigned screenloc[3]= {PAGE1START,PAGE2START,PAGE3START};
#endif
unsigned freelatch = FREESTART;

long 	lasttimecount;
long 	frameon;

unsigned	wallheight[MAXVIEWWIDTH];

fixed	tileglobal	= TILEGLOBAL;
fixed	mindist		= MINDIST;


//
// math tables
//
int			pixelangle[MAXVIEWWIDTH];
long		far finetangent[FINEANGLES/4];
fixed 		far sintable[ANGLES+ANGLES/4],far *costable = sintable+(ANGLES/4);

//
// refresh variables
//
fixed	viewx,viewy;			// the focal point
int		viewangle;
fixed	viewsin,viewcos;



fixed	FixedByFrac (fixed a, fixed b);
void	TransformActor (objtype *ob);
void	BuildTables (void);
void	ClearScreen (void);
int		CalcRotate (objtype *ob);
void	DrawScaleds (void);
void	CalcTics (void);
void	FixOfs (void);
void	ThreeDRefresh (void);



//
// wall optimization variables
//
int		lastside;		// true for vertical
long	lastintercept;
int		lasttilehit;


//
// ray tracing variables
//
int			focaltx,focalty,viewtx,viewty;

int			midangle,angle;
unsigned	xpartial,ypartial;
unsigned	xpartialup,xpartialdown,ypartialup,ypartialdown;
unsigned	xinttile,yinttile;

unsigned	tilehit;
unsigned	pixx;

int		xtile,ytile;
int		xtilestep,ytilestep;
long	xintercept,yintercept;
long	xstep,ystep;

int		horizwall[MAXWALLTILES],vertwall[MAXWALLTILES];


/*
=============================================================================

						 LOCAL VARIABLES

=============================================================================
*/


void AsmRefresh (void);			// in WL_DR_A.ASM

/*
============================================================================

			   3 - D  DEFINITIONS

============================================================================
*/


//==========================================================================


/*
========================
=
= FixedByFrac
=
= multiply a 16/16 bit, 2's complement fixed point number by a 16 bit
= fraction, passed as a signed magnitude 32 bit number
=
========================
*/

#pragma warn -rvl			// I stick the return value in with ASMs

fixed FixedByFrac (fixed a, fixed b)
{
//
// setup
//
asm	mov	si,[WORD PTR b+2]	// sign of result = sign of fraction

asm	mov	ax,[WORD PTR a]
asm	mov	cx,[WORD PTR a+2]

asm	or	cx,cx
asm	jns	aok:				// negative?
asm	neg	cx
asm	neg	ax
asm	sbb	cx,0
asm	xor	si,0x8000			// toggle sign of result
aok:

//
// multiply  cx:ax by bx
//
asm	mov	bx,[WORD PTR b]
asm	mul	bx					// fraction*fraction
asm	mov	di,dx				// di is low word of result
asm	mov	ax,cx				//
asm	mul	bx					// units*fraction
asm add	ax,di
asm	adc	dx,0

//
// put result dx:ax in 2's complement
//
asm	test	si,0x8000		// is the result negative?
asm	jz	ansok:
asm	neg	dx
asm	neg	ax
asm	sbb	dx,0

ansok:;

}

#pragma warn +rvl

//==========================================================================

/*
========================
=
= TransformActor
=
= Takes paramaters:
=   gx,gy		: globalx/globaly of point
=
= globals:
=   viewx,viewy		: point of view
=   viewcos,viewsin	: sin/cos of viewangle
=   scale		: conversion from global value to screen value
=
= sets:
=   screenx,transx,transy,screenheight: projected edge location and size
=
========================
*/


//
// transform actor
//
void TransformActor (objtype *ob)
{
	fixed gx,gy,gxt,gyt,nx,ny;
	long	temp;

//
// translate point to view centered coordinates
//
	gx = ob->x-viewx;
	gy = ob->y-viewy;

//
// calculate newx
//
	gxt = FixedByFrac(gx,viewcos);
	gyt = FixedByFrac(gy,viewsin);
	nx = gxt-gyt-ACTORSIZE;		// fudge the shape forward a bit, because
								// the midpoint could put parts of the shape
								// into an adjacent wall

//
// calculate newy
//
	gxt = FixedByFrac(gx,viewsin);
	gyt = FixedByFrac(gy,viewcos);
	ny = gyt+gxt;

//
// calculate perspective ratio
//
	ob->transx = nx;
	ob->transy = ny;

	if (nx<mindist)			// too close, don't overflow the divide
	{
	  ob->viewheight = 0;
	  return;
	}

	ob->viewx = centerx + ny*scale/nx;	// DEBUG: use assembly divide

//
// calculate height (heightnumerator/(nx>>8))
//
	asm	mov	ax,[WORD PTR heightnumerator]
	asm	mov	dx,[WORD PTR heightnumerator+2]
	asm	idiv	[WORD PTR nx+1]			// nx>>8
	asm	mov	[WORD PTR temp],ax
	asm	mov	[WORD PTR temp+2],dx

	ob->viewheight = temp;
}

//==========================================================================

/*
========================
=
= TransformTile
=
= Takes paramaters:
=   tx,ty		: tile the object is centered in
=
= globals:
=   viewx,viewy		: point of view
=   viewcos,viewsin	: sin/cos of viewangle
=   scale		: conversion from global value to screen value
=
= sets:
=   screenx,transx,transy,screenheight: projected edge location and size
=
= Returns true if the tile is withing getting distance
=
========================
*/

boolean TransformTile (int tx, int ty, int *dispx, int *dispheight)
{
	fixed gx,gy,gxt,gyt,nx,ny;
	long	temp;

//
// translate point to view centered coordinates
//
	gx = ((long)tx<<TILESHIFT)+0x8000-viewx;
	gy = ((long)ty<<TILESHIFT)+0x8000-viewy;

//
// calculate newx
//
	gxt = FixedByFrac(gx,viewcos);
	gyt = FixedByFrac(gy,viewsin);
	nx = gxt-gyt-0x2000;		// 0x2000 is size of object

//
// calculate newy
//
	gxt = FixedByFrac(gx,viewsin);
	gyt = FixedByFrac(gy,viewcos);
	ny = gyt+gxt;


//
// calculate perspective ratio
//
	if (nx<mindist)			// too close, don't overflow the divide
	{
		*dispheight = 0;
		return false;
	}

	*dispx = centerx + ny*scale/nx;	// DEBUG: use assembly divide

//
// calculate height (heightnumerator/(nx>>8))
//
	asm	mov	ax,[WORD PTR heightnumerator]
	asm	mov	dx,[WORD PTR heightnumerator+2]
	asm	idiv	[WORD PTR nx+1]			// nx>>8
	asm	mov	[WORD PTR temp],ax
	asm	mov	[WORD PTR temp+2],dx

	*dispheight = temp;

//
// see if it should be grabbed
//
	if (nx<TILEGLOBAL && ny>-TILEGLOBAL/2 && ny<TILEGLOBAL/2)
		return true;
	else
		return false;
}

//==========================================================================

/*
====================
=
= CalcHeight
=
= Calculates the height of xintercept,yintercept from viewx,viewy
=
====================
*/

#pragma warn -rvl			// I stick the return value in with ASMs

int	CalcHeight (void)
{
	fixed gxt,gyt,nx;
	long	gx,gy;

	gx = xintercept-viewx;
	gxt = FixedByFrac(gx,viewcos);

	gy = yintercept-viewy;
	gyt = FixedByFrac(gy,viewsin);

	nx = gxt-gyt;

  //
  // calculate perspective ratio (heightnumerator/(nx>>8))
  //
	if (nx<mindist)
		nx=mindist;			// don't let divide overflow

	asm	mov	ax,[WORD PTR heightnumerator]
	asm	mov	dx,[WORD PTR heightnumerator+2]
	asm	idiv	[WORD PTR nx+1]			// nx>>8
}


//==========================================================================

/*
===================
=
= ScalePost
=
===================
*/

long		postsource;
unsigned	postx;
unsigned	postwidth;

// hand values to asm in scalepost
static unsigned sp_dst,sp_cnt,sp_c,sp_yd,sp_yw,sp_texseg;
static byte sp_mask;

void near ScalePost()
{
   int i,h,yd,c,yw,half,top,bottom,cnt;
   unsigned x,k;
   long lc;

   half = viewheight/2;

   for(i=0;i<postwidth;i++)
   {
      x = postx+i;
      h = wallheight[x]>>3;
      if(h<=0) continue;
      yd = h;

      top = half-h;
      if(top<0) top=0;
      bottom = half+h-1;
      c = h;
      yw = 127;

      if(bottom>=viewheight)
      {
         lc = (long)h - 64L*(bottom-(viewheight-1));
         if(lc<=0)
         {
            k = (unsigned)((-lc)/yd)+1;
            lc += (long)k*yd;
            yw -= k;
         }
         c = (int)lc;
         bottom = viewheight-1;
      }
      if(yw<0) continue;

      cnt = bottom-top+1;
      if(cnt<=0) continue;

      sp_mask = 1<<(x&3);
      VGAMAPMASK(sp_mask);

      sp_dst = bufferofs+ylookup[bottom]+(x>>2);
      sp_cnt = cnt;
      sp_c = c;
      sp_yd = yd;
      sp_yw = yw;
      sp_texseg = *(((unsigned *)&postsource)+1) + ((unsigned)postsource>>4);

asm	push	si
asm	push	di
asm	push	ds
asm	mov	ax,0xa000
asm	mov	es,ax
asm	mov	di,[sp_dst]
asm	mov	cx,[sp_cnt]
asm	mov	bx,[sp_c]
asm	mov	dx,[sp_yd]
asm	mov	si,[sp_yw]
asm	mov	ax,[sp_texseg]
asm	mov	ds,ax
asm	mov	al,[si]
spix:
asm	mov	es:[di],al
asm	sub	di,80
asm	dec	cx
asm	jz	sdone
asm	sub	bx,64
asm	jg	spix
swrap:
asm	add	bx,dx
asm	dec	si
asm	or	bx,bx
asm	jle	swrap
asm	or	si,si
asm	js	sdone
asm	mov	al,[si]
asm	jmp	spix
sdone:
asm	pop	ds
asm	pop	di
asm	pop	si
   }
}

void  FarScalePost (void)				// just so other files can call
{
	ScalePost ();
}


/*
====================
=
= HitVertWall
=
= tilehit bit 7 is 0, because it's not a door tile
= if bit 6 is 1 and the adjacent tile is a door tile, use door side pic
=
====================
*/

void HitVertWall (void)
{
	int			wallpic;
	unsigned	texture;

	amseen[xtile][(unsigned)(yintercept>>TILESHIFT)] = 1;		// for the automap
	texture = (yintercept>>2)&0x3f80;
	if (xtilestep == -1)
	{
		texture = 0x3f80-texture;
		xintercept += TILEGLOBAL;
	}
	wallheight[pixx] = CalcHeight();

	if (lastside==1 && lastintercept == xtile && lasttilehit == tilehit)
	{
		// in the same wall type as last time, so check for optimized draw
		if (texture == (unsigned)postsource)
		{
		// wide scale
			postwidth++;
			wallheight[pixx] = wallheight[pixx-1];
			return;
		}
		else
		{
			ScalePost ();
			(unsigned)postsource = texture;
			postwidth = 1;
			postx = pixx;
		}
	}
	else
	{
	// new wall
		if (lastside != -1)				// if not the first scaled post
			ScalePost ();

		lastside = true;
		lastintercept = xtile;

		lasttilehit = tilehit;
		postx = pixx;
		postwidth = 1;

		if (tilehit & 0x40)
		{								// check for adjacent doors
			ytile = yintercept>>TILESHIFT;
			if ( tilemap[xtile-xtilestep][ytile]&0x80 )
				wallpic = DOORWALL+3;
			else
				wallpic = vertwall[tilehit & ~0x40];
		}
		else
			wallpic = vertwall[tilehit];

		*( ((unsigned *)&postsource)+1) = (unsigned)PM_GetPage(wallpic);
		(unsigned)postsource = texture;

	}
}


/*
====================
=
= HitHorizWall
=
= tilehit bit 7 is 0, because it's not a door tile
= if bit 6 is 1 and the adjacent tile is a door tile, use door side pic
=
====================
*/

void HitHorizWall (void)
{
	int			wallpic;
	unsigned	texture;

	amseen[(unsigned)(xintercept>>TILESHIFT)][ytile] = 1;		// for the automap
	texture = (xintercept>>2)&0x3f80;
	if (ytilestep == -1)
		yintercept += TILEGLOBAL;
	else
		texture = 0x3f80-texture;
	wallheight[pixx] = CalcHeight();

	if (lastside==0 && lastintercept == ytile && lasttilehit == tilehit)
	{
		// in the same wall type as last time, so check for optimized draw
		if (texture == (unsigned)postsource)
		{
		// wide scale
			postwidth++;
			wallheight[pixx] = wallheight[pixx-1];
			return;
		}
		else
		{
			ScalePost ();
			(unsigned)postsource = texture;
			postwidth = 1;
			postx = pixx;
		}
	}
	else
	{
	// new wall
		if (lastside != -1)				// if not the first scaled post
			ScalePost ();

		lastside = 0;
		lastintercept = ytile;

		lasttilehit = tilehit;
		postx = pixx;
		postwidth = 1;

		if (tilehit & 0x40)
		{								// check for adjacent doors
			xtile = xintercept>>TILESHIFT;
			if ( tilemap[xtile][ytile-ytilestep]&0x80 )
				wallpic = DOORWALL+2;
			else
				wallpic = horizwall[tilehit & ~0x40];
		}
		else
			wallpic = horizwall[tilehit];

		*( ((unsigned *)&postsource)+1) = (unsigned)PM_GetPage(wallpic);
		(unsigned)postsource = texture;
	}

}

//==========================================================================

/*
====================
=
= HitHorizDoor
=
====================
*/

void HitHorizDoor (void)
{
	unsigned	texture,doorpage,doornum;

	amseen[(unsigned)(xintercept>>TILESHIFT)][ytile] = 1;		// for the automap
	doornum = tilehit&0x7f;
	texture = ( (xintercept-doorposition[doornum]) >> 2) &0x3f80;

	wallheight[pixx] = CalcHeight();

	if (lasttilehit == tilehit)
	{
	// in the same door as last time, so check for optimized draw
		if (texture == (unsigned)postsource)
		{
		// wide scale
			postwidth++;
			wallheight[pixx] = wallheight[pixx-1];
			return;
		}
		else
		{
			ScalePost ();
			(unsigned)postsource = texture;
			postwidth = 1;
			postx = pixx;
		}
	}
	else
	{
		if (lastside != -1)				// if not the first scaled post
			ScalePost ();			// draw last post
	// first pixel in this door
		lastside = 2;
		lasttilehit = tilehit;
		postx = pixx;
		postwidth = 1;

		switch (doorobjlist[doornum].lock)
		{
		case dr_normal:
			doorpage = DOORWALL;
			break;
		case dr_lock1:
			doorpage = DOORWALL+6;
			break;
		case dr_lock2:
			doorpage = DOORWALL+16;
			break;
		case dr_lock3:
		case dr_lock4:
			doorpage = DOORWALL+6;
			break;
		case dr_elevator:
			doorpage = DOORWALL+4;
			break;
		}

		*( ((unsigned *)&postsource)+1) = (unsigned)PM_GetPage(doorpage);
		(unsigned)postsource = texture;
	}
}

//==========================================================================

/*
====================
=
= HitVertDoor
=
====================
*/

void HitVertDoor (void)
{
	unsigned	texture,doorpage,doornum;

	amseen[xtile][(unsigned)(yintercept>>TILESHIFT)] = 1;		// for the automap
	doornum = tilehit&0x7f;
	texture = ( (yintercept-doorposition[doornum]) >> 2) &0x3f80;

	wallheight[pixx] = CalcHeight();

	if (lasttilehit == tilehit)
	{
	// in the same door as last time, so check for optimized draw
		if (texture == (unsigned)postsource)
		{
		// wide scale
			postwidth++;
			wallheight[pixx] = wallheight[pixx-1];
			return;
		}
		else
		{
			ScalePost ();
			(unsigned)postsource = texture;
			postwidth = 1;
			postx = pixx;
		}
	}
	else
	{
		if (lastside != -1)				// if not the first scaled post
			ScalePost ();			// draw last post
	// first pixel in this door
		lastside = 2;
		lasttilehit = tilehit;
		postx = pixx;
		postwidth = 1;

		switch (doorobjlist[doornum].lock)
		{
		case dr_normal:
			doorpage = DOORWALL;
			break;
		case dr_lock1:
			doorpage = DOORWALL+6;
			break;
		case dr_lock2:
			doorpage = DOORWALL+16;
			break;
		case dr_lock3:
		case dr_lock4:
			doorpage = DOORWALL+6;
			break;
		case dr_elevator:
			doorpage = DOORWALL+4;
			break;
		}

		*( ((unsigned *)&postsource)+1) = (unsigned)PM_GetPage(doorpage+1);
		(unsigned)postsource = texture;
	}
}

//==========================================================================


/*
====================
=
= HitHorizPWall
=
= A pushable wall in action has been hit
=
====================
*/

void HitHorizPWall (void)
{
	int			wallpic;
	unsigned	texture,offset;

	amseen[(unsigned)(xintercept>>TILESHIFT)][ytile] = 1;		// for the automap
	texture = (xintercept>>2)&0x3f80;
	offset = pwallpos<<10;
	if (ytilestep == -1)
		yintercept += TILEGLOBAL-offset;
	else
	{
		texture = 0x3f80-texture;
		yintercept += offset;
	}

	wallheight[pixx] = CalcHeight();

	if (lasttilehit == tilehit)
	{
		// in the same wall type as last time, so check for optimized draw
		if (texture == (unsigned)postsource)
		{
		// wide scale
			postwidth++;
			wallheight[pixx] = wallheight[pixx-1];
			return;
		}
		else
		{
			ScalePost ();
			(unsigned)postsource = texture;
			postwidth = 1;
			postx = pixx;
		}
	}
	else
	{
	// new wall
		if (lastside != -1)				// if not the first scaled post
			ScalePost ();

		lasttilehit = tilehit;
		postx = pixx;
		postwidth = 1;

		wallpic = horizwall[tilehit&63];

		*( ((unsigned *)&postsource)+1) = (unsigned)PM_GetPage(wallpic);
		(unsigned)postsource = texture;
	}

}


/*
====================
=
= HitVertPWall
=
= A pushable wall in action has been hit
=
====================
*/

void HitVertPWall (void)
{
	int			wallpic;
	unsigned	texture,offset;

	amseen[xtile][(unsigned)(yintercept>>TILESHIFT)] = 1;		// for the automap
	texture = (yintercept>>2)&0x3f80;
	offset = pwallpos<<10;
	if (xtilestep == -1)
	{
		xintercept += TILEGLOBAL-offset;
		texture = 0x3f80-texture;
	}
	else
		xintercept += offset;

	wallheight[pixx] = CalcHeight();

	if (lasttilehit == tilehit)
	{
		// in the same wall type as last time, so check for optimized draw
		if (texture == (unsigned)postsource)
		{
		// wide scale
			postwidth++;
			wallheight[pixx] = wallheight[pixx-1];
			return;
		}
		else
		{
			ScalePost ();
			(unsigned)postsource = texture;
			postwidth = 1;
			postx = pixx;
		}
	}
	else
	{
	// new wall
		if (lastside != -1)				// if not the first scaled post
			ScalePost ();

		lasttilehit = tilehit;
		postx = pixx;
		postwidth = 1;

		wallpic = vertwall[tilehit&63];

		*( ((unsigned *)&postsource)+1) = (unsigned)PM_GetPage(wallpic);
		(unsigned)postsource = texture;
	}

}

//==========================================================================

//==========================================================================

#if 0
/*
=====================
=
= ClearScreen
=
=====================
*/

void ClearScreen (void)
{
 unsigned floor=egaFloor[gamestate.episode*10+mapon],
	  ceiling=egaCeiling[gamestate.episode*10+mapon];

  //
  // clear the screen
  //
asm	mov	dx,GC_INDEX
asm	mov	ax,GC_MODE + 256*2		// read mode 0, write mode 2
asm	out	dx,ax
asm	mov	ax,GC_BITMASK + 255*256
asm	out	dx,ax

asm	mov	dx,40
asm	mov	ax,[viewwidth]
asm	shr	ax,3
asm	sub	dx,ax					// dx = 40-viewwidth/8

asm	mov	bx,[viewwidth]
asm	shr	bx,4					// bl = viewwidth/16
asm	mov	bh,BYTE PTR [viewheight]
asm	shr	bh,1					// half height

asm	mov	ax,[ceiling]
asm	mov	es,[screenseg]
asm	mov	di,[bufferofs]

toploop:
asm	mov	cl,bl
asm	rep	stosw
asm	add	di,dx
asm	dec	bh
asm	jnz	toploop

asm	mov	bh,BYTE PTR [viewheight]
asm	shr	bh,1					// half height
asm	mov	ax,[floor]

bottomloop:
asm	mov	cl,bl
asm	rep	stosw
asm	add	di,dx
asm	dec	bh
asm	jnz	bottomloop


asm	mov	dx,GC_INDEX
asm	mov	ax,GC_MODE + 256*10		// read mode 1, write mode 2
asm	out	dx,ax
asm	mov	al,GC_BITMASK
asm	out	dx,al

}
#endif
//==========================================================================

unsigned vgaCeiling[]=
{
#ifndef SPEAR
 0x1d1d,0x1d1d,0x1d1d,0x1d1d,0x1d1d,0x1d1d,0x1d1d,0x1d1d,0x1d1d,0xbfbf,
 0x4e4e,0x4e4e,0x4e4e,0x1d1d,0x8d8d,0x4e4e,0x1d1d,0x2d2d,0x1d1d,0x8d8d,
 0x1d1d,0x1d1d,0x1d1d,0x1d1d,0x1d1d,0x2d2d,0xdddd,0x1d1d,0x1d1d,0x9898,

 0x1d1d,0x9d9d,0x2d2d,0xdddd,0xdddd,0x9d9d,0x2d2d,0x4d4d,0x1d1d,0xdddd,
 0x7d7d,0x1d1d,0x2d2d,0x2d2d,0xdddd,0xd7d7,0x1d1d,0x1d1d,0x1d1d,0x2d2d,
 0x1d1d,0x1d1d,0x1d1d,0x1d1d,0xdddd,0xdddd,0x7d7d,0xdddd,0xdddd,0xdddd
#else
 0x6f6f,0x4f4f,0x1d1d,0xdede,0xdfdf,0x2e2e,0x7f7f,0x9e9e,0xaeae,0x7f7f,
 0x1d1d,0xdede,0xdfdf,0xdede,0xdfdf,0xdede,0xe1e1,0xdcdc,0x2e2e,0x1d1d,0xdcdc
#endif
};

/*
=====================
=
= VGAClearScreen
=
=====================
*/

void VGAClearScreen (void)
{
 unsigned ceiling=vgaCeiling[gamestate.episode*10+mapon];

  //
  // clear the screen
  //
asm	mov	dx,SC_INDEX
asm	mov	ax,SC_MAPMASK+15*256	// write through all planes
asm	out	dx,ax

asm	mov	dx,80
asm	mov	ax,[viewwidth]
asm	shr	ax,2
asm	sub	dx,ax					// dx = 40-viewwidth/2

asm	mov	bx,[viewwidth]
asm	shr	bx,3					// bl = viewwidth/8
asm	mov	bh,BYTE PTR [viewheight]
asm	shr	bh,1					// half height

asm	mov	es,[screenseg]
asm	mov	di,[bufferofs]
asm	mov	ax,[ceiling]

asm xor ch,ch // from Ripper on DieHard Wolfers, fix in case the whole display fills with bg color

toploop:
asm	mov	cl,bl
asm	rep	stosw
asm	add	di,dx
asm	dec	bh
asm	jnz	toploop

asm	mov	bh,BYTE PTR [viewheight]
asm	shr	bh,1					// half height
asm	mov	ax,0xd7d7

bottomloop:
asm	mov	cl,bl
asm	rep	stosw
asm	add	di,dx
asm	dec	bh
asm	jnz	bottomloop
}

//==========================================================================

/*
=====================
=
= CalcRotate
=
=====================
*/

int	CalcRotate (objtype *ob)
{
	int	angle,viewangle;

	// this isn't exactly correct, as it should vary by a trig value,
	// but it is close enough with only eight rotations

	viewangle = player->angle + (centerx - ob->viewx)/8;

	if (ob->obclass == rocketobj || ob->obclass == hrocketobj)
		angle =  (viewangle-180)- ob->angle;
	else
		angle =  (viewangle-180)- dirangle[ob->dir];

	angle+=ANGLES/16;
	while (angle>=ANGLES)
		angle-=ANGLES;
	while (angle<0)
		angle+=ANGLES;

	if (ob->state->rotate == 2)             // 2 rotation pain frame
		return 4*(angle/(ANGLES/2));        // seperated by 3 (art layout...)

	return angle/(ANGLES/8);
}


/*
=====================
=
= DrawScaleds
=
= Draws all objects that are visable
=
=====================
*/

#define MAXVISABLE	50

typedef struct
{
	int	viewx,
		viewheight,
		shapenum;
} visobj_t;

visobj_t	vislist[MAXVISABLE],*visptr,*visstep,*farthest;

void DrawScaleds (void)
{
	int 		i,least,numvisable,height;
	byte		*tilespot,*visspot;
	unsigned	spotloc;

	statobj_t	*statptr;
	objtype		*obj;

	visptr = &vislist[0];

//
// place static objects
//
	for (statptr = &statobjlist[0] ; statptr !=laststatobj ; statptr++)
	{
		if ((visptr->shapenum = statptr->shapenum) == -1)
			continue;						// object has been deleted

		if (!*statptr->visspot)
			continue;						// not visable

		if (TransformTile (statptr->tilex,statptr->tiley
			,&visptr->viewx,&visptr->viewheight) && statptr->flags & FL_BONUS)
		{
			GetBonus (statptr);
			continue;
		}

		if (!visptr->viewheight)
			continue;						// to close to the object

		if (visptr < &vislist[MAXVISABLE-1])	// don't let it overflow
			visptr++;
	}

//
// place active objects
//
	for (obj = player->next;obj;obj=obj->next)
	{
		if (!(visptr->shapenum = obj->state->shapenum))
			continue;						// no shape

		spotloc = (obj->tilex<<6)+obj->tiley;	// optimize: keep in struct?
		visspot = &spotvis[0][0]+spotloc;
		tilespot = &tilemap[0][0]+spotloc;

		//
		// could be in any of the nine surrounding tiles
		//
		if (*visspot
		|| ( *(visspot-1) && !*(tilespot-1) )
		|| ( *(visspot+1) && !*(tilespot+1) )
		|| ( *(visspot-65) && !*(tilespot-65) )
		|| ( *(visspot-64) && !*(tilespot-64) )
		|| ( *(visspot-63) && !*(tilespot-63) )
		|| ( *(visspot+65) && !*(tilespot+65) )
		|| ( *(visspot+64) && !*(tilespot+64) )
		|| ( *(visspot+63) && !*(tilespot+63) ) )
		{
			obj->active = true;
			TransformActor (obj);
			if (!obj->viewheight)
				continue;						// too close or far away

			visptr->viewx = obj->viewx;
			visptr->viewheight = obj->viewheight;
			if (visptr->shapenum == -1)
				visptr->shapenum = obj->temp1;	// special shape

			if (obj->state->rotate)
				visptr->shapenum += CalcRotate (obj);

			if (visptr < &vislist[MAXVISABLE-1])	// don't let it overflow
				visptr++;
			obj->flags |= FL_VISABLE;
		}
		else
			obj->flags &= ~FL_VISABLE;
	}

//
// draw from back to front
//
	numvisable = visptr-&vislist[0];

	if (!numvisable)
		return;									// no visable objects

	for (i = 0; i<numvisable; i++)
	{
		least = 32000;
		for (visstep=&vislist[0] ; visstep<visptr ; visstep++)
		{
			height = visstep->viewheight;
			if (height < least)
			{
				least = height;
				farthest = visstep;
			}
		}
		//
		// draw farthest
		//
		ScaleShape(farthest->viewx,farthest->shapenum,farthest->viewheight);

		farthest->viewheight = 32000;
	}

}

//==========================================================================

/*
==============
=
= DrawPlayerWeapon
=
= Draw the player's hands
=
==============
*/

int	weaponscale[NUMWEAPONS] = {SPR_KNIFEREADY,SPR_PISTOLREADY
	,SPR_MACHINEGUNREADY,SPR_CHAINREADY,SPR_FLAMEREADY,SPR_ROCKETREADY};

void DrawPlayerWeapon (void)
{
	int	shapenum;

#ifndef SPEAR
	if (gamestate.victoryflag)
	{
		if (player->state == &s_deathcam && (TimeCount&32) )
			SimpleScaleShape(viewwidth/2,SPR_DEATHCAM,128);
		return;
	}
#endif

	if (gamestate.weapon != -1)
	{
		shapenum = weaponscale[gamestate.weapon]+gamestate.weaponframe;
		bufferofs += 2880;
		SimpleScaleShape(viewwidth/2,shapenum,128);
		bufferofs -= 2880;
	}

	if (demorecord || demoplayback)
		SimpleScaleShape(viewwidth/2,SPR_DEMO,128);
}


//==========================================================================


/*
=====================
=
= CalcTics
=
=====================
*/

void CalcTics (void)
{
	long	newtime;

//
// calculate tics since last refresh for adaptive timing
//
	if (lasttimecount > TimeCount)
		TimeCount = lasttimecount;		// if the game was paused a LONG time

	do
	{
		newtime = TimeCount;
		tics = newtime-lasttimecount;
	} while (!tics);			// make sure at least one tic passes

	lasttimecount = newtime;

#ifdef FILEPROFILE
		strcpy (scratch,"\tTics:");
		itoa (tics,str,10);
		strcat (scratch,str);
		strcat (scratch,"\n");
		write (profilehandle,scratch,strlen(scratch));
#endif

	if (tics>MAXTICS)
	{
		TimeCount -= (tics-MAXTICS);
		tics = MAXTICS;
	}
}


//==========================================================================


/*
========================
=
= FixOfs
=
========================
*/

void	FixOfs (void)
{
	VW_ScreenToScreen (displayofs,bufferofs,viewwidth/8,viewheight);
}


//==========================================================================


/*
====================
=
= WallRefresh
=
====================
*/

void WallRefresh (void)
{
//
// set up variables for this view
//
	viewangle = player->angle;
	midangle = viewangle*(FINEANGLES/ANGLES);
	viewsin = sintable[viewangle];
	viewcos = costable[viewangle];
	viewx = player->x - FixedByFrac(focallength,viewcos);
	viewy = player->y + FixedByFrac(focallength,viewsin);

	focaltx = viewx>>TILESHIFT;
	focalty = viewy>>TILESHIFT;

	viewtx = player->x >> TILESHIFT;
	viewty = player->y >> TILESHIFT;

	xpartialdown = viewx&(TILEGLOBAL-1);
	xpartialup = TILEGLOBAL-xpartialdown;
	ypartialdown = viewy&(TILEGLOBAL-1);
	ypartialup = TILEGLOBAL-ypartialdown;

	lastside = -1;			// the first pixel is on a new wall
	AsmRefresh ();
	ScalePost ();			// no more optimization on last post
}

//==========================================================================

/*
========================
=
= ThreeDRefresh
=
========================
*/

void	ThreeDRefresh (void)
{
// this wouldn't need to be done except for my debugger/video wierdness
	outportb (SC_INDEX,SC_MAPMASK);


// the page we're about to draw into was on screen two flips ago.

	if (tics < 2)
	{
		while (inportb (STATUS_REGISTER_1) & 8)
			;
		while (!(inportb (STATUS_REGISTER_1) & 8))
			;
	}

//
// clear out the traced array
//
asm	mov	ax,ds
asm	mov	es,ax
asm	mov	di,OFFSET spotvis
asm	xor	ax,ax
asm	mov	cx,2048							// 64*64 / 2
asm	rep stosw

	bufferofs += screenofs;

//
// follow the walls from there to the right, drawwing as we go
//
	VGAClearScreen ();

	WallRefresh ();

//
// draw all the scaled images
//
	DrawScaleds();			// draw scaled stuff
	DrawPlayerWeapon ();	// draw player's hands

//
// show screen and time last cycle
//
	if (fizzlein)
	{
		FizzleFade(bufferofs,displayofs+screenofs,viewwidth,viewheight,20,false);
		fizzlein = false;

		lasttimecount = TimeCount = 0;		// don't make a big tic count

	}

	bufferofs -= screenofs;
	

// draw HUD

	DrawFace();
	DrawHealth();
	DrawAmmo();
	DrawKeys();
	DrawWeapon();

	displayofs = bufferofs;

	asm	cli
	asm	mov	cx,[displayofs]
	asm	mov	dx,3d4h		// CRTC address register
	asm	mov	al,0ch		// start address high register
	asm	out	dx,al
	asm	inc	dx
	asm	mov	al,ch
	asm	out	dx,al   	// set the high byte
	asm	sti

	bufferofs += SCREENSIZE;
	if (bufferofs > PAGE3START)
		bufferofs = PAGE1START;

	frameon++;
	PM_NextFrame();
}


//===========================================================================


/*
=============================================================================

						 JAGUAR AUTOMAP

=============================================================================
*/

byte	far amseen[MAPSIZE][MAPSIZE];	// tiles the renderer has drawn

#define AM_TILE		8			// tile size
#define AM_SIZE		(MAPSIZE*AM_TILE) // automap size
#define AM_PAN		2			// pan tics
#define AM_TEXTX	8			// text x offset
#define AM_TEXTY	8			// text y offset
#define AM_ARROW	1			// player dir sprites
#define AM_VDOOR	9			// vert door def
#define AM_HDOOR	10			// horiz door def
#define AM_WALL		11			// walls def
#define AM_ICONS	(AM_WALL+64)

byte far am_doorpic[2][64] =
{
	{0,0,0,252,123,0,0,0,0,0,252,122,122,122,0,0,0,0,252,122,121,122,0,0,0,0,252,122,121,122,0,0,0,0,252,122,121,122,0,0,0,0,252,122,121,122,0,0,0,0,252,122,122,122,0,0,0,0,0,252,123,0,0,0},
	{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,122,122,122,122,122,122,0,123,122,121,121,121,121,122,123,252,122,122,122,122,122,122,252,0,252,252,252,252,252,252,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
};

byte far am_arrowpic[8][64] =
{
	{255,255,255,255,71,255,255,255,255,255,255,76,73,71,255,255,255,255,76,73,73,73,71,255,255,77,77,77,71,73,77,77,255,255,255,77,71,73,255,255,255,255,255,77,71,73,255,255,255,255,255,77,71,73,255,255,255,255,255,255,255,255,255,255},
	{255,255,255,255,255,255,255,255,255,255,76,72,72,71,71,255,255,255,255,76,72,75,71,255,255,255,76,71,75,72,73,255,255,76,72,75,72,77,73,255,255,77,75,72,77,255,73,255,255,255,77,77,255,255,255,255,255,255,255,255,255,255,255,255},
	{255,255,255,255,255,255,255,255,255,255,255,255,77,255,255,255,255,255,255,255,77,76,255,255,255,77,77,77,77,73,76,255,255,71,71,71,71,73,73,71,255,73,73,73,73,73,71,255,255,255,255,255,77,71,255,255,255,255,255,255,77,255,255,255},
	{255,255,255,255,255,255,255,255,255,255,77,76,255,255,255,255,255,77,75,72,76,255,76,255,255,77,72,75,71,76,72,255,255,255,77,72,75,72,72,255,255,255,255,77,72,75,71,255,255,255,73,73,73,71,71,255,255,255,255,255,255,255,255,255},
	{255,255,255,73,71,77,255,255,255,255,255,73,71,77,255,255,255,255,255,73,71,77,255,255,255,77,77,73,71,77,77,77,255,255,71,73,73,73,76,255,255,255,255,71,73,76,255,255,255,255,255,255,71,255,255,255,255,255,255,255,255,255,255,255},
	{255,255,255,255,255,255,255,255,255,255,255,255,77,77,255,255,255,73,255,77,72,75,77,255,255,73,77,72,75,72,76,255,255,73,72,75,71,76,255,255,255,71,75,72,76,255,255,255,255,71,71,72,72,76,255,255,255,255,255,255,255,255,255,255},
	{255,255,255,255,77,255,255,255,255,255,255,71,77,255,255,255,255,255,71,73,73,73,73,73,255,71,73,73,71,71,71,71,255,255,76,73,77,77,77,77,255,255,255,76,77,255,255,255,255,255,255,255,77,255,255,255,255,255,255,255,255,255,255,255},
	{255,255,255,255,255,255,255,255,255,71,71,73,73,73,255,255,255,71,75,72,77,255,255,255,255,72,72,75,72,77,255,255,255,72,76,71,75,72,77,255,255,76,255,76,72,75,77,255,255,255,255,255,76,77,255,255,255,255,255,255,255,255,255,255},
};

memptr		am_seg;
byte		far *am_icon;
byte		far *am_cell;


/*
=====================
=
= AM_BuildWall
=
=====================
*/

void AM_BuildWall (int tile)
{
	byte	far *page,far *dest;
	int		x,y;

	page = MK_FP((unsigned)PM_GetPage (horizwall[tile]),0);
	dest = am_icon + (AM_WALL+tile)*64;
	for (y=0;y<AM_TILE;y++)
		for (x=0;x<AM_TILE;x++)
			dest[y*AM_TILE+x] = page[(x*16+8)*128 + y*16+8];
}


/*
=====================
=
= AM_BuildMap
=
=====================
*/

void AM_BuildMap (void)
{
	int		x,y,t,i;
	byte	built[64];

	_fmemset (am_icon,0,AM_ICONS*64);
	for (i=0;i<8;i++)
		for (t=0;t<64;t++)
			am_icon[(AM_ARROW+i)*64+t] = am_arrowpic[i][t] == 255 ? 0 : am_arrowpic[i][t];
	_fmemcpy (am_icon+AM_VDOOR*64,am_doorpic[0],64);
	_fmemcpy (am_icon+AM_HDOOR*64,am_doorpic[1],64);

	memset (built,0,sizeof(built));
	_fmemset (am_cell,0,MAPSIZE*MAPSIZE);
	for (y=0;y<MAPSIZE;y++)
		for (x=0;x<MAPSIZE;x++)
		{
			if (!amseen[x][y] || !(t = tilemap[x][y]))
				continue;
			if ((t & 0xc0) == 0x80)
				am_cell[y*MAPSIZE+x] = doorobjlist[t&0x7f].vertical ? AM_VDOOR : AM_HDOOR;
			else if ((t &= 63) != 0)
			{
				if (!built[t])
				{
					AM_BuildWall (t);
					built[t] = true;
				}
				am_cell[y*MAPSIZE+x] = AM_WALL+t;
			}
		}

	i = ((90-player->angle+360+22)%360)/45;
	am_cell[player->tiley*MAPSIZE+player->tilex] = AM_ARROW+i;
}


/*
=====================
=
= AM_Draw
=
= Draws the 512x512 map with its corner at orgx,orgy on screen
=
=====================
*/

void AM_Draw (int orgx, int orgy)
{
	int		plane,sy,bx,mx,my;
	byte	mask,icon;
	byte	far *dest,far *row,far *pix;

	for (plane=0;plane<4;plane++)
	{
		mask = 1<<plane;
		VGAMAPMASK(mask);
		for (sy=0;sy<200;sy++)
		{
			dest = MK_FP(SCREENSEG,bufferofs+ylookup[sy]);
			my = orgy+sy;
			if (my < 0 || my >= AM_SIZE)
			{
				_fmemset (dest,0,SCREENWIDTH);
				continue;
			}
			row = am_cell + (my>>3)*MAPSIZE;
			pix = am_icon + ((my&7)<<3);
			mx = orgx+plane;
			for (bx=0;bx<SCREENWIDTH;bx++,mx+=4)
			{
				if (mx < 0 || mx >= AM_SIZE || !(icon = row[mx>>3]))
					dest[bx] = 0;
				else
					dest[bx] = pix[((unsigned)icon<<6)+(mx&7)];
			}
		}
	}
	VGAMAPMASK(15);
}


/*
=====================
=
= Automap
=
=====================
*/

void Automap (void)
{
	int		orgx,orgy,dx,dy;
	long	lasttime,t;
	boolean	redraw,fadein;
	byte	scan;
	char	str[40],num[8];

	FinishPaletteShifts ();					// drop any flash; it comes back after
	VW_FadeOut ();

	PM_UnlockMainMem ();					// let the buffer push out wall pages
	MM_GetPtr (&am_seg,(long)AM_ICONS*64+MAPSIZE*MAPSIZE);
	MM_SetLock (&am_seg,true);
	JB_BuildFont ();						// for the header
	PM_CheckMainMem ();						// note what was pushed out, relock the rest
	am_icon = MK_FP((unsigned)am_seg,0);
	am_cell = am_icon + AM_ICONS*64;
	AM_BuildMap ();

	strcpy (str,"Mission: ");
	strcat (str,itoa (JI_MapMission (),num,10));
	strcat (str,"  Floor: ");
	strcat (str,itoa (JI_MapFloor (),num,10));

	orgx = (int)(player->x>>13) - 160;
	orgy = (int)(player->y>>13) - 100;

	while (Keyboard[sc_Slash])
		;
	IN_ClearKeysDown ();

	redraw = true;
	fadein = true;
	lasttime = TimeCount;
	do
	{
		if (redraw)
		{
			AM_Draw (orgx,orgy);
			JB_DrawString (AM_TEXTX,AM_TEXTY,str);
			displayofs = bufferofs;
			VW_SetScreen (displayofs,0);
			bufferofs += SCREENSIZE;
			if (bufferofs > PAGE3START)
				bufferofs = PAGE1START;
			redraw = false;
			if (fadein)
			{
				VW_FadeIn ();
				fadein = false;
				lasttime = TimeCount;
			}
		}

		t = TimeCount-lasttime;
		if (t)
		{
			lasttime += t;
			if (t > 10)
				t = 10;
			dx = dy = 0;
			if (Keyboard[sc_LeftArrow])
				dx -= AM_PAN*(int)t;
			if (Keyboard[sc_RightArrow])
				dx += AM_PAN*(int)t;
			if (Keyboard[sc_UpArrow])
				dy -= AM_PAN*(int)t;
			if (Keyboard[sc_DownArrow])
				dy += AM_PAN*(int)t;
			if (dx || dy)
			{
				orgx += dx;
				orgy += dy;
				if (orgx < -160)
					orgx = -160;
				if (orgx > AM_SIZE-160)
					orgx = AM_SIZE-160;
				if (orgy < -100)
					orgy = -100;
				if (orgy > AM_SIZE-100)
					orgy = AM_SIZE-100;
				redraw = true;
			}
		}

		scan = LastScan;
	} while (scan != sc_Slash && scan != sc_Escape && scan != sc_Return
		&& scan != sc_Space && scan != sc_Control && scan != sc_Alt);

	while (Keyboard[scan])
		;
	IN_ClearKeysDown ();

	VW_FadeOut ();
	MM_SetLock (&am_seg,false);
	MM_FreePtr (&am_seg);
	JB_FreeFont ();
	PM_CheckMainMem ();						// give the space back to wall pages

	ThreeDRefresh ();
	VW_FadeIn ();
}
