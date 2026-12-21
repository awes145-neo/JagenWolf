// WL_AGENT.C

#include "WL_DEF.H"
#pragma hdrstop


/*
=============================================================================

						 LOCAL CONSTANTS

=============================================================================
*/

#define MAXMOUSETURN	10

#define MOVESCALE		150l
#define BACKMOVESCALE	100l
#define ANGLESCALE		20

// jaguar movement defines
#define JAGWALKSPEED	240
#define JAGRUNSPEED		400
#define JAGSTOPSPEED	0x18ffl
#define JAGFRICTION		225
#define JAGMOVESCALE	192
#define JAGTURNWALK		48
#define JAGTURNRUN		72
#define JAGTURNMOVE		24
#define JAGTURNDELAY	14
#define JAGTURNEASE		5
#define JAGTURNSTOP		9

/*
=============================================================================

						 GLOBAL VARIABLES

=============================================================================
*/



//
// player state info
//
boolean		running;
long		thrustspeed;

unsigned	plux,pluy;			// player coordinates scaled to unsigned

int			anglefrac;
long		jagmomx,jagmomy;
int			jagturn;
int			jagturntics;
int			gotgatgun;	// JR
int			statusPicTimer;	// timer for statpics
unsigned	specialStatusPic;	// tells to redraw this pic for a time frame
int			painPicIndex;	// painindex
int			flameanim = 0;
int			holdtics;	// how long the fire key has been held

objtype		*LastAttacker;

/*
=============================================================================

						 LOCAL VARIABLES

=============================================================================
*/


void	T_Player (objtype *ob);
void	JagMovement (objtype *ob);
void	MovePlayer (long xmove, long ymove);
void	T_Attack (objtype *ob);

statetype s_player = {false,0,0,T_Player,NULL,NULL};
statetype s_attack = {false,0,0,T_Attack,NULL,NULL};


long	playerxmove,playerymove;

struct atkinf
{
	char	tics,attack,frame;		// attack is 1 for gun, 2 for knife
} attackinfo[6][14] =

{
{ {6,0,1},{6,2,2},{6,0,3},{6,-1,4} },
{ {6,0,1},{6,1,2},{6,0,3},{6,-1,4} },
{ {5,0,1},{4,1,2},{5,3,3},{4,-1,4} },
{ {4,0,1},{4,1,2},{4,4,3},{4,-1,4} },
{ {6,0,1},{9,1,2},{9,4,3},{6,-1,4} },
{ {6,0,1},{6,1,2},{6,0,3},{6,-1,4} },
};


// hold delays
int	holddelay[NUMWEAPONS] =
{
	0,		// knife
	8,		// pistol
	0,		// machine gun
	0,		// chain gun
	0,		// flamethrower
	8		// rocket launcher
};

int	holdframe[NUMWEAPONS] =
{
	0,		// knife
	4,		// pistol
	0,		// machine gun
	0,		// chain gun
	0,		// flamethrower
	3		// rocket launcher
};


int	strafeangle[9] = {0,90,180,270,45,135,225,315,0};

void DrawWeapon (void);
void GiveWeapon (int weapon);
void	GiveAmmo (int ammo);
void RocketAttack (void);
void FlamethrowerAttack (void);

extern	statetype s_rocket;
extern	statetype s_fire1;

//===========================================================================

//----------

void Attack (void);
void Use (void);
void Search (objtype *ob);
void SelectWeapon (void);
void SelectItem (void);

//----------

boolean TryMove (objtype *ob);
void T_Player (objtype *ob);

void ClipMove (objtype *ob, long xmove, long ymove);

/*
=============================================================================

						CONTROL STUFF

=============================================================================
*/

/*
======================
=
= CheckWeaponChange
=
= Keys 1-4 change weapons
=
======================
*/

void CheckWeaponChange (void)
{
	int	i;

	// no ammo and no rocketlauncher or flamethrower means you absolutely need to use the knife
	if (!gamestate.ammo && gamestate.weapon != wp_rocket && gamestate.weapon != wp_flamethrower)
	{
		if (!gamestate.hasweapon[wp_rocket] && !gamestate.hasweapon[wp_flamethrower])
		return;
	}

	for (i=wp_knife ; i<NUMWEAPONS ; i++)
		if (gamestate.hasweapon[i])
		if (buttonstate[bt_readyknife+i-wp_knife])
		{
			gamestate.weapon = gamestate.chosenweapon = i;
			DrawWeapon ();
			DrawAmmo ();
			return;
		}
}


/*
=======================
=
= ControlMovement
=
= Takes controlx,controly, and buttonstate[bt_strafe]
=
= Changes the player's angle and position
=
= There is an angle hack because when going 70 fps, the roundoff becomes
= significant
=
=======================
*/

void ControlMovement (objtype *ob)
{
	long	oldx,oldy;
	int		angle;
	int		angleunits;

	thrustspeed = 0;

	oldx = player->x;
	oldy = player->y;

	if (!demoplayback && !demorecord)
		JagMovement (ob);

//
// side to side move
//
	if (buttonstate[bt_strafe])
	{
	//
	// strafing
	//
	//
		if (controlx > 0)
		{
			angle = ob->angle - ANGLES/4;
			if (angle < 0)
				angle += ANGLES;
			Thrust (angle,controlx*MOVESCALE);	// move to left
		}
		else if (controlx < 0)
		{
			angle = ob->angle + ANGLES/4;
			if (angle >= ANGLES)
				angle -= ANGLES;
			Thrust (angle,-controlx*MOVESCALE);	// move to right
		}
	}
	else
	{
	//
	// not strafing
	//
		anglefrac += controlx;
		angleunits = anglefrac/ANGLESCALE;
		anglefrac -= angleunits*ANGLESCALE;
		ob->angle -= angleunits;

		if (ob->angle >= ANGLES)
			ob->angle -= ANGLES;
		if (ob->angle < 0)
			ob->angle += ANGLES;

	}

//
// forward/backwards move
//
	if (controly < 0)
	{
		Thrust (ob->angle,-controly*MOVESCALE);	// move forwards
		}
		else if (controly > 0)
		{
			angle = ob->angle + ANGLES/2;
			if (angle >= ANGLES)
				angle -= ANGLES;
		Thrust (angle,controly*BACKMOVESCALE);		// move backwards
	}

	if (gamestate.victoryflag)		// watching the BJ actor
		return;

//
// calculate total move
//
	playerxmove = player->x - oldx;
	playerymove = player->y - oldy;
}

/*
=============================================================================

					STATUS WINDOW STUFF

=============================================================================
*/


/*
==================
=
= StatusDrawPic
=
==================
*/

void StatusDrawPic (unsigned x, unsigned y, unsigned picnum)
{
	unsigned	temp;
	
	if (picnum < STARTPICS || picnum >= STARTPICS+NUMPICS)
		return;		// don't fuck vmem

	// load the pic if not already in the memory. if purged it loads
	// once more
	if (!grsegs[picnum])
	{
		CA_CacheGrChunk (picnum);
		if (!grsegs[picnum])
			return;		// sparse/missing chunk
		MM_SetPurge (&grsegs[picnum],3);	// keep cached, purgeable if memory runs short
	}

	temp = bufferofs;
	bufferofs += screenofs;

	VL_MemToScreen (grsegs[picnum], pictable[picnum-STARTPICS].width, pictable[picnum-STARTPICS].height, x*8, y);



	bufferofs = temp;
}


/*
==================
=
= DrawFace
=
==================
*/

void DrawFace (void)
{
	int displayhealth;
	
	// redraw if timer is on
	if (statusPicTimer > 0)
	{
		if (!godmode) {
		StatusDrawPic (2,160,specialStatusPic);
		return;
		}
	}
	
	if (gamestate.health)
	{
		// shmmm
		displayhealth = gamestate.health > 100 ? 100 : gamestate.health;
		
		if (godmode)
			StatusDrawPic (2,160,GODMODEFACE1PIC+gamestate.faceframe);
		else
			StatusDrawPic (2,160,FACE1APIC+3*((100-displayhealth)/16)+gamestate.faceframe);
	}
	else
	{
#ifndef SPEAR
	 if (LastAttacker->obclass == needleobj)
	   StatusDrawPic (2,160,FACE8APIC);
	 else
#endif
	   StatusDrawPic (2,160,FACE8APIC);
	}
}


/*
===============
=
= UpdateFace
=
= Calls draw face if time to change
=
===============
*/

#define FACETICS	70

int	facecount;

void	UpdateFace (void)
{
	// decrease timer
	if (statusPicTimer > 0)
		statusPicTimer -= tics;

	if (SD_SoundPlaying() == GETGATLINGSND)
	  return;

	facecount += tics;
	if (facecount > US_RndT())
	{
		gamestate.faceframe = (US_RndT()>>6);
		if (gamestate.faceframe==3)
			gamestate.faceframe = 1;

		facecount = 0;
		DrawFace ();
	}
}



/*
===============
=
= LatchNumber
=
= right justifies and pads with blanks
=
===============
*/

void	LatchNumber (int x, int y, int width, long number)
{
	unsigned	length,c;
	char	str[20];

	ltoa (number,str,10);

	length = strlen (str);

	while (length<width)
	{
		StatusDrawPic (x,y,N_BLANKPIC);
		x+=2;
		width--;
	}

	c= length <= width ? 0 : length-width;

	while (c<length)
	{
		StatusDrawPic (x,y,str[c]-'0'+ N_0PIC);
		x+=2;
		c++;
	}
}


/*
===============
=
= DrawHealth
=
===============
*/

void	DrawHealth (void)
{
	LatchNumber (6,170,3,gamestate.health);
}


/*
===============
=
= TakeDamage
=
===============
*/

#define PAINCENTER	15

void	TakeDamage (int points,objtype *attacker)
{
	float fangle;
	int damageAngle, angleDiff;
	int painLevel, displayhealth;
	long deltax, deltay;
	
	LastAttacker = attacker;

	if (gamestate.victoryflag)
		return;
	if (gamestate.difficulty==gd_baby)
	  points>>=2;

	if (!godmode)
		gamestate.health -= points;

	if (gamestate.health<=0)
	{
		gamestate.health = 0;
		playstate = ex_died;
		killerobj = attacker;
	}

	StartDamageFlash (points);

	gotgatgun=0;

	//
	// based on health, determine pain picture
	// show pain picture
	//
	if (attacker != NULL && points > 0)
	{
		// calculate health
		displayhealth = gamestate.health > 100 ? 100 : gamestate.health;
		if (displayhealth < 0)
			displayhealth = 0;
		
		// determine based on pain
		painLevel = (100 - displayhealth) / 15 + 1;
		if (painLevel > 7)
			painLevel = 7;
		if (painLevel < 1)
			painLevel = 1;
		
		// calculate the angle from player's viewpoint
		deltax = attacker->x - player->x;
		deltay = player->y - attacker->y;
		fangle = atan2(deltay, deltax);
		if (fangle < 0)
			fangle = M_PI*2 + fangle;
		damageAngle = (int)(fangle / (M_PI*2) * ANGLES);
		
		// calculate angle diff
		angleDiff = damageAngle - player->angle;
		
		// from 0 to 360
		while (angleDiff < 0)
			angleDiff += ANGLES;
		while (angleDiff >= ANGLES)
			angleDiff -= ANGLES;
		
		// determine direction
		// near middle is the normal face
		// otherwise 0-180 is left, 180-360 is right
		if (angleDiff < PAINCENTER || angleDiff > ANGLES-PAINCENTER)
		{
			// cancel a side pain face, but not a pickup picture
			if (statusPicTimer > 0 && specialStatusPic >= PAINLEFT1PIC
				&& specialStatusPic <= PAINRIGHT7PIC)
				statusPicTimer = 0;
			gamestate.faceframe = 0;
		}
		else
		{
			if (angleDiff < ANGLES/2)
			{
				// l
				painPicIndex = PAINLEFT1PIC + (painLevel - 1);
			}
			else
			{
				// r
				painPicIndex = PAINRIGHT1PIC + (painLevel - 1);
			}

			specialStatusPic = painPicIndex;
			StatusDrawPic (2,160,painPicIndex);
			statusPicTimer = 50;	// show for 1.5 abouttttttt
		}
		facecount = 0;
	}

	DrawHealth ();
	DrawFace ();
}


/*
===============
=
= HealSelf
=
===============
*/

void	HealSelf (int points)
{
	gamestate.health += points;
	if (gamestate.health>100)
		gamestate.health = 100;

	DrawHealth ();
	gotgatgun = 0;	// JR
	DrawFace ();
}


//===========================================================================

/*
===============
=
= GivePoints
=
===============
*/

void	GivePoints (long points)
{
	gamestate.score += points;
}

//===========================================================================

/*
==================
=
= DrawWeapon
=
==================
*/

void DrawWeapon (void)
{
	int pic;
	switch (gamestate.weapon)
	{
	case wp_knife:
		pic = KNIFEPIC; // blancc
		break;
	case wp_pistol:
		pic = GUNPIC; // pistol to chaingun have same icon
		break;
	case wp_machinegun:
		pic = MACHINEGUNPIC;
		break;
	case wp_chaingun:
		pic = GATLINGGUNPIC;
		break;
	case wp_rocket:
		pic = MUTANTBJPIC;	// rocket icon
		break;
	case wp_flamethrower:
		pic = FUELICN;	// fuel icon
		break;
	default:
		return;		// vmem can fuck up while in the death swing
	}
	StatusDrawPic (36,162,pic);
}


/*
==================
=
= DrawKeys
=
==================
*/

void DrawKeys (void)
{
	if (gamestate.keys & 1)
		StatusDrawPic (28,170,GOLDKEYPIC);

	if (gamestate.keys & 2)
		StatusDrawPic (12,170,SILVERKEYPIC);
}



/*
==================
=
= GiveWeapon
=
==================
*/

void GiveWeapon (int weapon)
{
	if (weapon == wp_rocket)
		;	// rockets give their own ammo
	else if (weapon == wp_flamethrower)
		;	// flamethrower gives its own fuel
	else
	GiveAmmo (6);

	gamestate.hasweapon[weapon] = true;
	
	// in mathematical terms, if weapon<gamestate.chosenweapon, we don't switch
	// this does work, but the fact is that if you have a rocketlauncher and pickup a flamethrower,
	// even though it's a new weapon, it won't switch to that
	// oh well lmao
	if (weapon > gamestate.weapon)
	{
		gamestate.weapon = gamestate.chosenweapon = weapon;
	DrawWeapon ();
	}
}


//===========================================================================

/*
===============
=
= DrawAmmo
=
===============
*/

// awes145's editorial
// this code decides what ammo number to display based on the weapon selected
// flamethrower is selected, it shows fuel
// rocket launcher shows... rockets
// otherwise it shows regular ammo
// i will mention this however: there is a bug where running out of bullets will switch to the knife
// and still show the other (?) ammo counts
// i don't know because this game is fucking crashing
void	DrawAmmo (void)
{
	if (gamestate.weapon == wp_rocket)
		LatchNumber (30,170,3,gamestate.rockets);
	else if (gamestate.weapon == wp_flamethrower)
		LatchNumber (30,170,3,gamestate.fuel);
	else
		LatchNumber (30,170,3,gamestate.ammo);
}


/*
===============
=
= GiveAmmo
=
===============
*/

void	GiveAmmo (int ammo)
{
	if (!gamestate.ammo)				// knife was out
	{
		if (!gamestate.attackframe)
		{
			gamestate.weapon = gamestate.chosenweapon;
			DrawWeapon ();
		}
	}
	// what this is meant to do is keep the ammo at 199 if you don't have the bandolier
	// the bandolier just sets the new gamestate.maxammo to 299
	// this is reset during death counts, as i'm not trying to be so generous as the folks at MacPlay/Interplay/whatever and whoever the fuck did the ports with this in
	// also rest in peace rebecca heineman
	gamestate.ammo += ammo;
	if (gamestate.ammo > gamestate.maxammo)
		gamestate.ammo = gamestate.maxammo;
	DrawAmmo ();
}

//===========================================================================

/*
==================
=
= GiveKey
=
==================
*/

void GiveKey (int key)
{
	gamestate.keys |= (1<<key);
	DrawKeys ();
}



/*
=============================================================================

							MOVEMENT

=============================================================================
*/


/*
===================
=
= GetBonus
=
===================
*/
void GetBonus (statobj_t *check)
{
	switch (check->itemnumber)
	{
	case	bo_firstaid:
		if (gamestate.health >= 100)
			return;

		SD_PlaySound (HEALTH2SND);
		HealSelf (25);
		break;

	case	bo_key1:
	case	bo_key2:
	case	bo_key3: // it's funny... as far as 3 and 4 are concerned they're unused. i think this is a catacomb 3-d leftover actually lmao
	case	bo_key4:
		GiveKey (check->itemnumber - bo_key1);
		SD_PlaySound (GETKEYSND);
		break;

	case	bo_cross:
		SD_PlaySound (BONUS1SND);
		gamestate.health += 4;
		if (gamestate.health > 200)
			gamestate.health = 200;
		gamestate.treasurecount++;
		DrawHealth ();
		DrawFace ();
		break;
	case	bo_chalice:
		SD_PlaySound (BONUS2SND);
		gamestate.health += 4;
		if (gamestate.health > 200)
			gamestate.health = 200;
		gamestate.treasurecount++;
		DrawHealth ();
		DrawFace ();
		break;
	case	bo_bible:
		SD_PlaySound (BONUS3SND);
		gamestate.health += 4;
		if (gamestate.health > 200)
			gamestate.health = 200;
		gamestate.treasurecount++;
		DrawHealth ();
		DrawFace ();
		break;
	case	bo_crown:
		SD_PlaySound (BONUS4SND);
		gamestate.health += 4;
		if (gamestate.health > 200)
			gamestate.health = 200;
		gamestate.treasurecount++;
		DrawHealth ();
		DrawFace ();
		break;

	case	bo_clip:
		if (gamestate.ammo == gamestate.maxammo)
			return;

		SD_PlaySound (GETAMMOSND);
		GiveAmmo (10);
		break;
	case	bo_clip2:
		if (gamestate.ammo == gamestate.maxammo)
			return;

		SD_PlaySound (GETAMMOSND);
		GiveAmmo (10);
		break;
	case	bo_25clip:
		if (gamestate.ammo == gamestate.maxammo)
		  return;
		SD_PlaySound (GETAMMOSND);
		// really trying to make this engine like the mac lmao
		// ...of course with my own engine quirks
		// minus the improved graphics ofc
		// that comment above was from AMP, so just replace mac with jaguar
		if (gamestate.difficulty == gd_baby)
			GiveAmmo (40);
		else
			GiveAmmo (20);
		break;

	case	bo_machinegun:
		SD_PlaySound (GETMACHINESND);
		GiveWeapon (wp_machinegun);
		specialStatusPic = GOTGATLINGPIC;
		StatusDrawPic (2,160,GOTGATLINGPIC);
		statusPicTimer = 150;
		facecount = 0;
		gotgatgun = 1;
		break;
	case	bo_chaingun:
		SD_PlaySound (GETGATLINGSND);
		GiveWeapon (wp_chaingun);

		specialStatusPic = GOTGATLINGPIC;
		StatusDrawPic (2,160,GOTGATLINGPIC);
		statusPicTimer = 150;
		facecount = 0;
		gotgatgun = 1;
		break;

	case	bo_rocket:
		SD_PlaySound (GETGATLINGSND);
		GiveWeapon (wp_rocket);
		gamestate.rockets += 8;
		if (gamestate.rockets > gamestate.maxrockets)
			gamestate.rockets = gamestate.maxrockets;
		specialStatusPic = GOTGATLINGPIC;
		StatusDrawPic (2,160,GOTGATLINGPIC);
		statusPicTimer = 150;
		facecount = 0;
		gotgatgun = 1;
		DrawAmmo ();
		break;

	case	bo_rocketammo:
		if (gamestate.rockets == gamestate.maxrockets)
			return;

		SD_PlaySound (GETAMMOSND);
		gamestate.rockets += 8;
		if (gamestate.rockets > gamestate.maxrockets)
			gamestate.rockets = gamestate.maxrockets;
		DrawAmmo ();
		break;

	case	bo_fuel:
		if (gamestate.fuel == 99)
			return;

		SD_PlaySound (GETAMMOSND);
		gamestate.fuel += 14;
		if (gamestate.fuel > 99)
			gamestate.fuel = 99;
		DrawAmmo ();
		break;

	case	bo_flamethrower:
		GiveWeapon (wp_flamethrower);
		gamestate.fuel += 14;
		if (gamestate.fuel > 99)
			gamestate.fuel = 99;
		SD_PlaySound (GETGATLINGSND);
		specialStatusPic = GOTGATLINGPIC;
		StatusDrawPic (2,160,GOTGATLINGPIC);
		statusPicTimer = 150;
		facecount = 0;
		gotgatgun = 1;
		DrawAmmo ();
		break;

	case	bo_fullheal:
		SD_PlaySound (UNOUP);
		gamestate.health = 200;
		DrawHealth ();
		gamestate.treasurecount++;
		break;

	case	bo_food:
		if (gamestate.health >= 100)
			return;

		SD_PlaySound (HEALTH1SND);
		HealSelf (10);
		break;

	case	bo_alpo:
		if (gamestate.health >= 100)
			return;

		SD_PlaySound (HEALTH1SND);
		HealSelf (4);
		break;

	case	bo_gibs:
		if (gamestate.health >10)
			return;

		SD_PlaySound (SLURPIESND);
		HealSelf (1);
		break;

		case	bo_bandolier:
		if (gamestate.maxammo >= 350)
			return;

		SD_PlaySound (GETAMMOSND);
		
		if (gamestate.maxammo < 250)
			gamestate.maxammo = 250;
		else if (gamestate.maxammo == 250)
			gamestate.maxammo = 350;
		
		if (gamestate.ammo > gamestate.maxammo)
			gamestate.ammo = gamestate.maxammo;
		GiveAmmo (12); // gotta give the user something lol
		DrawAmmo ();
		break;
// i would leave secret schematics in the game's pictures but since CA_FarRead doesn't like reading anything over 64K...

	case	bo_spear:
		spearflag = true;
		spearx = player->x;
		speary = player->y;
		spearangle = player->angle;
		playstate = ex_completed;
	}

	StartBonusFlash ();
	check->shapenum = -1;			// remove from list
}


/*
===================
=
= TryMove
=
= returns true if move ok
= debug: use pointers to optimize
===================
*/

boolean TryMove (objtype *ob)
{
	int			xl,yl,xh,yh,x,y;
	objtype		*check;
	long		deltax,deltay;

	xl = (ob->x-PLAYERSIZE) >>TILESHIFT;
	yl = (ob->y-PLAYERSIZE) >>TILESHIFT;

	xh = (ob->x+PLAYERSIZE) >>TILESHIFT;
	yh = (ob->y+PLAYERSIZE) >>TILESHIFT;

//
// check for solid walls
//
	for (y=yl;y<=yh;y++)
		for (x=xl;x<=xh;x++)
		{
			check = actorat[x][y];
			if (check && check<objlist)
				return false;
		}

//
// check for actors
//
	if (yl>0)
		yl--;
	if (yh<MAPSIZE-1)
		yh++;
	if (xl>0)
		xl--;
	if (xh<MAPSIZE-1)
		xh++;

	for (y=yl;y<=yh;y++)
		for (x=xl;x<=xh;x++)
		{
			check = actorat[x][y];
			if (check > objlist
			&& (check->flags & FL_SHOOTABLE) )
			{
				deltax = ob->x - check->x;
				if (deltax < -MINACTORDIST || deltax > MINACTORDIST)
					continue;
				deltay = ob->y - check->y;
				if (deltay < -MINACTORDIST || deltay > MINACTORDIST)
					continue;

				return false;
			}
		}

	return true;
}


/*
===================
=
= ClipMove
=
===================
*/

void ClipMove (objtype *ob, long xmove, long ymove)
{
	long	basex,basey;

	basex = ob->x;
	basey = ob->y;

	ob->x = basex+xmove;
	ob->y = basey+ymove;
	if (TryMove (ob))
		return;

	if (noclip && ob->x > 2*TILEGLOBAL && ob->y > 2*TILEGLOBAL &&
	ob->x < (((long)(mapwidth-1))<<TILESHIFT)
	&& ob->y < (((long)(mapheight-1))<<TILESHIFT) )
		return;		// walk through walls


	ob->x = basex+xmove;
	ob->y = basey;
	if (TryMove (ob))
		return;

	ob->x = basex;
	ob->y = basey+ymove;
	if (TryMove (ob))
		return;

	ob->x = basex;
	ob->y = basey;
}

//==========================================================================

/*
===================
=
= VictoryTile
=
===================
*/

void VictoryTile (void)
{
#ifndef SPEAR
	SpawnBJVictory ();
#endif

	gamestate.victoryflag = true;
}


/*
===================
=
= Thrust
=
===================
*/

void Thrust (int angle, long speed)
{
	long xmove,ymove;


	//
	// ZERO FUNNY COUNTER IF MOVED!
	//
	#ifdef SPEAR
	if (speed)
		funnyticount = 0;
	#endif

	thrustspeed += speed;
//
// moving bounds speed
//
	if (speed >= MINDIST*2)
		speed = MINDIST*2-1;

	xmove = FixedByFrac(speed,costable[angle]);
	ymove = -FixedByFrac(speed,sintable[angle]);

	MovePlayer (xmove,ymove);
}


/*
===================
=
= MovePlayer
=
===================
*/

void MovePlayer (long xmove, long ymove)
{
	unsigned	offset;

	ClipMove(player,xmove,ymove);

	player->tilex = player->x >> TILESHIFT;		// scale to tile values
	player->tiley = player->y >> TILESHIFT;

	offset = farmapylookup[player->tiley]+player->tilex;
	player->areanumber = *(mapsegs[0] + offset) -AREATILE;

	if (*(mapsegs[1] + offset) == EXITTILE)
		VictoryTile ();
}


/*
===================
=
= JagThrust
=
===================
*/

void JagThrust (int angle, long speed)
{
	if (angle >= ANGLES)
		angle -= ANGLES;
	if (angle < 0)
		angle += ANGLES;

	jagmomx += FixedByFrac(speed,costable[angle]);
	jagmomy -= FixedByFrac(speed,sintable[angle]);
}


/*
===================
=
= JagSqrt
=
===================
*/

long JagSqrt (long n)
{
	long	root,bit;

	root = 0;
	bit = 1l<<30;
	while (bit > n)
		bit >>= 2;

	while (bit)
	{
		if (n >= root+bit)
		{
			n -= root+bit;
			root = (root>>1)+bit;
		}
		else
			root >>= 1;
		bit >>= 2;
	}

	return root;
}


/*
===================
=
= JagMovement
=
===================
*/

void JagMovement (objtype *ob)
{
	int		t,angleunits,turnmax,thrusting;
	long	speed,len2,len,xmove,ymove,oldx,oldy;

	for (t=0;t<tics;t++)
	{

		jagmomx = jagmomx*JAGFRICTION/256;
		jagmomy = jagmomy*JAGFRICTION/256;

		if (jagturn >= 0)
			jagturn -= JAGTURNEASE;
		else
			jagturn += JAGTURNEASE;
		if (jagturn >= -JAGTURNSTOP && jagturn <= JAGTURNSTOP)
			jagturn = 0;

		if (jagdirs & (JD_UP|JD_DOWN))
			turnmax = JAGTURNMOVE;
		else if (buttonstate[bt_run])
			turnmax = JAGTURNRUN;
		else
			turnmax = JAGTURNWALK;

		if (buttonstate[bt_run])
			speed = JAGRUNSPEED;
		else
			speed = JAGWALKSPEED;

		thrusting = false;

		if (buttonstate[bt_strafe])
		{
			if (jagdirs & JD_LEFT)
			{
				speed /= 2;
				JagThrust (ob->angle+ANGLES/4,speed);
				thrusting = true;
			}
			if (jagdirs & JD_RIGHT)
			{
				speed /= 2;
				JagThrust (ob->angle-ANGLES/4,speed);
				thrusting = true;
			}
			jagturntics = 0;
		}
		else if (jagdirs & JD_RIGHT)
		{
			if (jagturntics < 0)
				jagturntics = 0;
			if (jagturntics <= JAGTURNDELAY)
				jagturntics++;
			if (jagturntics > JAGTURNDELAY)
				jagturn = turnmax;
			else
				jagturn = turnmax/2;
		}
		else if (jagdirs & JD_LEFT)
		{
			if (jagturntics > 0)
				jagturntics = 0;
			if (jagturntics >= -JAGTURNDELAY)
				jagturntics--;
			if (jagturntics < -JAGTURNDELAY)
				jagturn = -turnmax;
			else
				jagturn = -turnmax/2;
		}
		else
			jagturntics = 0;

	//
	// turn
	//
		anglefrac += jagturn;
		angleunits = anglefrac/ANGLESCALE;
		anglefrac -= angleunits*ANGLESCALE;
		ob->angle -= angleunits;

		if (ob->angle >= ANGLES)
			ob->angle -= ANGLES;
		if (ob->angle < 0)
			ob->angle += ANGLES;

	//
	// forward/backwards
	//
		if (jagdirs & JD_UP)
		{
			JagThrust (ob->angle,speed);
			thrusting = true;
		}
		if (jagdirs & JD_DOWN)
		{
			JagThrust (ob->angle+ANGLES/2,speed);
			thrusting = true;
		}

		if (thrusting)
			thrustspeed += speed*175/8;

		len2 = jagmomx*jagmomx + jagmomy*jagmomy;
		if (len2 <= JAGSTOPSPEED && !thrusting)
		{
			jagmomx = jagmomy = 0;
			continue;
		}
		if (len2 > speed*speed)
		{
			len = JagSqrt (len2);
			jagmomx = jagmomx*speed/len;
			jagmomy = jagmomy*speed/len;
		}

		if (!jagmomx && !jagmomy)
			continue;

		xmove = jagmomx*JAGMOVESCALE/7;
		ymove = jagmomy*JAGMOVESCALE/7;
		oldx = player->x;
		oldy = player->y;

		MovePlayer (xmove,ymove);

		if (player->x != oldx+xmove || player->y != oldy+ymove)
			jagmomx = jagmomy = 0;
	}
}


/*
=============================================================================

								ACTIONS

=============================================================================
*/


/*
===============
=
= Cmd_Fire
=
===============
*/

void Cmd_Fire (void)
{
	buttonheld[bt_attack] = true;

	gamestate.weaponframe = 0;

	player->state = &s_attack;
	holdtics = 0;

	gamestate.attackframe = 0;
	gamestate.attackcount =
		attackinfo[gamestate.weapon][gamestate.attackframe].tics;
	gamestate.weaponframe =
		attackinfo[gamestate.weapon][gamestate.attackframe].frame;
}

//===========================================================================

/*
===============
=
= Cmd_Use
=
===============
*/

void Cmd_Use (void)
{
	int			checkx,checky,doornum,dir;
	boolean		elevatorok;


//
// find which cardinal direction the player is facing
//
	if (player->angle < ANGLES/8 || player->angle > 7*ANGLES/8)
	{
		checkx = player->tilex + 1;
		checky = player->tiley;
		dir = di_east;
		elevatorok = true;
	}
	else if (player->angle < 3*ANGLES/8)
	{
		checkx = player->tilex;
		checky = player->tiley-1;
		dir = di_north;
		elevatorok = false;
	}
	else if (player->angle < 5*ANGLES/8)
	{
		checkx = player->tilex - 1;
		checky = player->tiley;
		dir = di_west;
		elevatorok = true;
	}
	else
	{
		checkx = player->tilex;
		checky = player->tiley + 1;
		dir = di_south;
		elevatorok = false;
	}

	doornum = tilemap[checkx][checky];
	if (*(mapsegs[1]+farmapylookup[checky]+checkx) == PUSHABLETILE)
	{
	//
	// pushable wall
	//

		PushWall (checkx,checky,dir);
		return;
	}
	if (!buttonheld[bt_use] && doornum == ELEVATORTILE && elevatorok)
	{
	//
	// use elevator
	//
		buttonheld[bt_use] = true;

		tilemap[checkx][checky]++;		// flip switch
		if (*(mapsegs[0]+farmapylookup[player->tiley]+player->tilex) == ALTELEVATORTILE)
			playstate = ex_secretlevel;
		else
			playstate = ex_completed;
		SD_PlaySound (LEVELDONESND);
		SD_WaitSoundDone();
	}
	else if (!buttonheld[bt_use] && doornum & 0x80)
	{
		buttonheld[bt_use] = true;
		OperateDoor (doornum & ~0x80);
	}

}

/*
=============================================================================

						   PLAYER CONTROL

=============================================================================
*/



/*
===============
=
= SpawnPlayer
=
===============
*/

void SpawnPlayer (int tilex, int tiley, int dir)
{
	player->obclass = playerobj;
	player->active = true;
	player->tilex = tilex;
	player->tiley = tiley;
	player->areanumber =
		*(mapsegs[0] + farmapylookup[player->tiley]+player->tilex);
	player->x = ((long)tilex<<TILESHIFT)+TILEGLOBAL/2;
	player->y = ((long)tiley<<TILESHIFT)+TILEGLOBAL/2;
	player->state = &s_player;
	player->angle = (1-dir)*90;
	if (player->angle<0)
		player->angle += ANGLES;
	player->flags = FL_NEVERMARK;
	jagmomx = jagmomy = 0;
	jagturn = jagturntics = 0;
	Thrust (0,0);				// set some variables

	statusPicTimer = 0;			// clear pain picture timer on spawn
	InitAreas ();
}


//===========================================================================

/*
===============
=
= T_KnifeAttack
=
= Update player hands, and try to do damage when the proper frame is reached
=
===============
*/

void	KnifeAttack (objtype *ob)
{
	objtype *check,*closest;
	long	dist;

	SD_PlaySound (ATKKNIFESND);
// actually fire
	dist = 0x7fffffff;
	closest = NULL;
	for (check=ob->next ; check ; check=check->next)
		if ( (check->flags & FL_SHOOTABLE)
		&& (check->flags & FL_VISABLE)
		&& abs (check->viewx-centerx) < shootdelta
		)
		{
			if (check->transx < dist)
			{
				dist = check->transx;
				closest = check;
			}
		}

	if (!closest || dist> 0x18000l)
	{
	// missed

		return;
	}

// hit something
	DamageActor (closest,US_RndT() >> 4);
}



void	GunAttack (objtype *ob)
{
	objtype *check,*closest,*oldclosest;
	int		damage;
	int		dx,dy,dist;
	long	viewdist;

	switch (gamestate.weapon)
	{
	case wp_pistol:
		SD_PlaySound (ATKPISTOLSND);
		break;
	case wp_machinegun:
		SD_PlaySound (ATKMACHINEGUNSND);
		break;
	case wp_chaingun:
		SD_PlaySound (ATKGATLINGSND);
		break;
	case wp_rocket:
		SD_PlaySound (MISSILEFIRESND); // recycling sounds because it still works fine
		RocketAttack ();
		return;
	case wp_flamethrower:
		SD_PlaySound (FLAMETHROWERSND); // we only hear this in one level in main wolf3d so it's great to hear it used out of that one
		FlamethrowerAttack ();
		return;
	}

	madenoise = true;

//
// find potential targets
//
	viewdist = 0x7fffffffl;
	closest = NULL;

	while (1)
	{
		oldclosest = closest;

		for (check=ob->next ; check ; check=check->next)
			if ( (check->flags & FL_SHOOTABLE)
			&& (check->flags & FL_VISABLE)
			&& abs (check->viewx-centerx) < shootdelta
			)
			{
				if (check->transx < viewdist)
				{
					viewdist = check->transx;
					closest = check;
				}
			}

		if (closest == oldclosest)
			return;						// no more targets, all missed

	//
	// trace a line from player to enemey
	//
		if (CheckLine(closest))
			break;

	}

//
// hit something
//
	dx = abs(closest->tilex - player->tilex);
	dy = abs(closest->tiley - player->tiley);
	dist = dx>dy ? dx:dy;

	if (dist<2)
		damage = US_RndT() / 4;
	else if (dist<4)
		damage = US_RndT() / 6;
	else
	{
		if ( (US_RndT() / 12) < dist)		// missed
			return;
		damage = US_RndT() / 6;
	}

	DamageActor (closest,damage);
}

/*
===============
=
= RocketAttack
=
= Spawn a rocket from the player's position
===============
*/
// when i was coding this in i had a little bit of a dilemma
// the chaingun was already powerful enough and i found out that the flamethrower and rocket launcher were 5 and 6 sequently
// so i had the decision: nerf the flamethrower
// ...or make it the same and give the rocketlauncher some ungodly damage amount

void RocketAttack (void)
{
	objtype *newobj;
	long	deltax, deltay;

	if (!gamestate.rockets)
		return;

	madenoise = true;



	GetNewActor ();
	newobj = new;
	newobj->state = &s_rocket;
	newobj->ticcount = 1;

	newobj->tilex = player->tilex;
	newobj->tiley = player->tiley;
	newobj->x = player->x;
	newobj->y = player->y;
	
	// spawn rocket from player
	deltax = FixedByFrac(0x10000l, costable[player->angle]);
	deltay = -FixedByFrac(0x10000l, sintable[player->angle]);
	newobj->x += deltax;
	newobj->y += deltay;
	
	newobj->obclass = rocketobj;
	newobj->dir = nodir;
	newobj->angle = player->angle % ANGLES;
	newobj->speed = 0x2000l;
	newobj->flags = FL_NONMARK;
	newobj->temp1 = 1;	// playerfired, prob needs a better name but this will do
	newobj->active = true;
}

//===========================================================================

/*
===============
=
= FlamethrowerAttack
=
= Spawn a fireball projectile from flamethrower
===============
*/
// the original wolf3d was coded in such a way that the flames/rockets would phase through enemies
// i figured that we could make this more DOOM like and allow friendly fire between enemies
void FlamethrowerAttack (void)
{
	objtype *newobj;
	long	deltax, deltay;

	if (!gamestate.fuel)
		return;

	madenoise = true;



	GetNewActor ();
	newobj = new;
	newobj->state = &s_fire1;
	newobj->ticcount = 1;

	newobj->tilex = player->tilex;
	newobj->tiley = player->tiley;
	newobj->x = player->x;
	newobj->y = player->y;
	
	// you are now fake hitler
	deltax = FixedByFrac(0x10000l, costable[player->angle]);
	deltay = -FixedByFrac(0x10000l, sintable[player->angle]);
	newobj->x += deltax;
	newobj->y += deltay;

	newobj->obclass = fireobj;
	newobj->dir = nodir;
	newobj->angle = player->angle % ANGLES;
	newobj->speed = 0x2000l;
	newobj->flags = FL_NONMARK;
	newobj->temp1 = 1;	// playerfired
	newobj->active = true;
}

//===========================================================================

/*
===============
=
= VictorySpin
=
===============
*/

void VictorySpin (void)
{
	long	desty;

	if (player->angle > 270)
	{
		player->angle -= tics * 3;
		if (player->angle < 270)
			player->angle = 270;
	}
	else if (player->angle < 270)
	{
		player->angle += tics * 3;
		if (player->angle > 270)
			player->angle = 270;
	}

	desty = (((long)player->tiley-5)<<TILESHIFT)-0x3000;

	if (player->y > desty)
	{
		player->y -= tics*4096;
		if (player->y < desty)
			player->y = desty;
	}
}


//===========================================================================

/*
===============
=
= T_Attack
=
===============
*/

void	T_Attack (objtype *ob)
{
	struct	atkinf	*cur;

	UpdateFace ();

	if (gamestate.victoryflag)		// watching the BJ actor
	{
		VictorySpin ();
		return;
	}

	if ( buttonstate[bt_use] && !buttonheld[bt_use] )
		buttonstate[bt_use] = false;

	if ( buttonstate[bt_attack] && !buttonheld[bt_attack])
		buttonstate[bt_attack] = false;

	ControlMovement (ob);
	if (gamestate.victoryflag)		// watching the BJ actor
		return;

	plux = player->x >> UNSIGNEDSHIFT;			// scale to fit in unsigned
	pluy = player->y >> UNSIGNEDSHIFT;
	player->tilex = player->x >> TILESHIFT;		// scale to tile values
	player->tiley = player->y >> TILESHIFT;

//
// change frame and fire
//
	gamestate.attackcount -= tics;
	while (gamestate.attackcount <= 0)
	{
		cur = &attackinfo[gamestate.weapon][gamestate.attackframe];
		switch (cur->attack)
		{
		case -1:
			ob->state = &s_player;
			if (!gamestate.ammo && gamestate.weapon != wp_rocket && gamestate.weapon != wp_flamethrower)
			{
				// if no ammo, rocketlauncher, or flamethrower, switch back to the stabby thing
				gamestate.weapon = wp_knife;
				DrawWeapon ();
			}
			else if (!gamestate.rockets && gamestate.weapon == wp_rocket)
			{
				// if no rockets and weapon is rocket launcher, go to knife
				gamestate.weapon = wp_knife;
				DrawWeapon ();
			}
			else if (!gamestate.fuel && gamestate.weapon == wp_flamethrower)
			{
				//you might get the gist of this already
				gamestate.weapon = wp_knife;
				DrawWeapon ();
			}
			else
			{
				if (gamestate.weapon != gamestate.chosenweapon)
				{
					// once the game bombed out with a divide error because i forgot to include the last fire frame
					if ((gamestate.chosenweapon == wp_rocket && !gamestate.rockets) ||
						(gamestate.chosenweapon == wp_flamethrower && !gamestate.fuel))
					{
						// this was made to prevent a phantom weapon
						// in turn causing The Phantom Pain (is this trademarked by konami)
					}
					else
					{
						gamestate.weapon = gamestate.chosenweapon;
						DrawWeapon ();
					}
				}
			}
			gamestate.attackframe = gamestate.weaponframe = 0;
			if (buttonstate[bt_attack] && holddelay[gamestate.weapon])
				gamestate.weaponframe = holdframe[gamestate.weapon];
			return;

		case 4:
			if (gamestate.weapon == wp_rocket)
			{
				if (!gamestate.rockets)
					break;
			}
			else if (gamestate.weapon == wp_flamethrower)
			{
				if (!gamestate.fuel)
					break;
			}
			else
			{
			if (!gamestate.ammo)
				break;
			}
			if (buttonstate[bt_attack])
				gamestate.attackframe -= 2;
		case 1:
			if (gamestate.weapon == wp_rocket)
			{
				if (!gamestate.rockets)
				{	// out of rockets
					gamestate.attackframe++;
					break;
				}
			}
			else if (gamestate.weapon == wp_flamethrower)
			{
				if (!gamestate.fuel)
				{	// out of fuel
					gamestate.attackframe++;
					break;
				}
			}
			else
			{
			if (!gamestate.ammo)
			{	// can only happen with chain gun
				gamestate.attackframe++;
				break;
				}
			}
			GunAttack (ob);
		if (gamestate.weapon == wp_rocket)
			gamestate.rockets--;
		else if (gamestate.weapon == wp_flamethrower)
			gamestate.fuel--;
		else
			gamestate.ammo--;
		DrawAmmo ();
		break;

		case 2:
			KnifeAttack (ob);
			break;

		case 3:
			if (gamestate.weapon == wp_rocket)
			{
				if (gamestate.rockets && buttonstate[bt_attack])
					gamestate.attackframe -= 2;
			}
			else
			{
			if (gamestate.ammo && buttonstate[bt_attack])
				gamestate.attackframe -= 2;
			}
			break;
		}

		gamestate.attackcount += cur->tics;
		gamestate.attackframe++;
		gamestate.weaponframe =
			attackinfo[gamestate.weapon][gamestate.attackframe].frame;
	}

}



//===========================================================================

/*
===============
=
= T_Player
=
===============
*/

void	T_Player (objtype *ob)
{
	if (gamestate.victoryflag)		// watching the BJ actor
	{
		VictorySpin ();
		return;
	}

	UpdateFace ();
	CheckWeaponChange ();

	if ( buttonstate[bt_use] )
		Cmd_Use ();

	if ( buttonstate[bt_attack] && !buttonheld[bt_attack])
		Cmd_Fire ();
	else if (buttonstate[bt_attack] && holddelay[gamestate.weapon])
	{
		holdtics += tics;
		if (holdtics >= holddelay[gamestate.weapon])
			Cmd_Fire ();
	}
	else
		holdtics = 0;

	ControlMovement (ob);
	if (gamestate.victoryflag)		// watching the BJ actor
		return;

	if (gamestate.weapon == wp_flamethrower && ob->state == &s_player) {
		flameanim += tics;
		if (flameanim >= 6)
		{
			flameanim = 0;
			if (gamestate.weaponframe == 0) {
				gamestate.weaponframe = 1;
			} else {
				gamestate.weaponframe = 0;
			}
		}
	} else if (ob->state == &s_player) {
		if (holdtics)	// waiting to fire again with the button held
			gamestate.weaponframe = holdframe[gamestate.weapon];
		else
			gamestate.weaponframe = 0;
	}

	plux = player->x >> UNSIGNEDSHIFT;			// scale to fit in unsigned
	pluy = player->y >> UNSIGNEDSHIFT;
	player->tilex = player->x >> TILESHIFT;		// scale to tile values
	player->tiley = player->y >> TILESHIFT;
}


