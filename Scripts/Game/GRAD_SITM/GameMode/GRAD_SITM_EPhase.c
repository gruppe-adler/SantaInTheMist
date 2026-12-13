//------------------------------------------------------------------------------------------------
//! Phases of a Santa in the Mist match. Order matters: the game mode moves to the next value.
enum GRAD_SITM_EPhase
{
	WAITING,     //!< COALITION Lobby: slotting, briefing and freeze time (COALITION's own, no custom freeze)
	HEAD_START,  //!< 60 s: points picked, tasks created, Santa gets the sack
	HUNT,        //!< deliveries, signals, fights, exfil. The 60 minute clock runs here.
	ENDED        //!< winner and reason shown, after action screen follows
}

//------------------------------------------------------------------------------------------------
//! Why a match ended. Order = win condition priority (lower value wins a tie in the same second).
enum GRAD_SITM_EWinReason
{
	NONE,
	FINAL_DELIVERY,   //!< 1: Santa team delivered the final present
	EXFIL,            //!< 2: a hunter side held its exfil for 300 s
	LAST_SIDE_ALIVE,  //!< 3: only one side alive for 10 s
	TIMEOUT           //!< 4: 60 minutes over; last hunter side to carry the sack wins
}

//------------------------------------------------------------------------------------------------
//! The four teams. SANTA covers Santa and the elf (both civilian faction).
enum GRAD_SITM_ESide
{
	NONE,
	SANTA,
	SPECIAL_FORCES,  //!< US
	MAFIA,           //!< USSR, civilian look
	REBELS           //!< FIA
}
