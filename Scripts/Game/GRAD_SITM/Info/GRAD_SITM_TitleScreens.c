//------------------------------------------------------------------------------------------------
//! COALITION's intro title card and end screen drop the first two words of the mission name (they
//! expect "COA CO20 Name"), so "Santa in the Mist" came out as "THE MIST". Both get the full name
//! here, in a smaller font: the box fits about 12 letters at COALITION's size.
class GRAD_SITM_TitleScreens
{
	static const string TITLE = "SANTA IN THE MIST";
	static const int TITLE_FONT_SIZE = 180;   //!< COALITION's layouts use 400

	//------------------------------------------------------------------------------------------------
	static void Apply(Widget root)
	{
		if (!root)
			return;

		TextWidget title = TextWidget.Cast(root.FindAnyWidget("TitleText"));
		if (!title)
			return;

		title.SetText(TITLE);
		title.SetExactFontSize(TITLE_FONT_SIZE);
	}
}

//------------------------------------------------------------------------------------------------
//! End screen.
modded class COA_Outro
{
	override void OnMenuOpen()
	{
		super.OnMenuOpen();
		GRAD_SITM_TitleScreens.Apply(GetRootWidget());
	}

	//! COALITION reopens the end screen whenever it closes. While the world is torn down (leaving,
	//! stopping the Workbench) the game mode is gone, and the reopened screen crashed on it.
	override void OnMenuClose()
	{
		if (!COA_Gamemode.GetInstance())
			m_bAllowClose = true;

		super.OnMenuClose();
	}
}

//------------------------------------------------------------------------------------------------
//! Intro title card. Same steps as COALITION's method, which does not hand out the widget.
//! The boom is our copy of COALITION's cinematicBoom at a quarter of the volume.
modded class COA_PlayerMenuManager
{
	override void DisplayTitleCard()
	{
		Widget titleCard = GetGame().GetWorkspace().CreateWidgets("{4D2AE199F111C14A}UI/layouts/HUD/Intro/COA_Intro.layout");
		GRAD_SITM_TitleScreens.Apply(titleCard);
		AudioSystem.PlaySound("{5C2A91E0B00000F1}Sounds/SITM_IntroBoom.wav");
		GetGame().GetCallqueue().CallLater(RemoveTitleCardWidget, 4000, false, titleCard);
	}
}

//------------------------------------------------------------------------------------------------
//! End of the round. Same steps as COALITION's method, which plays the sound itself.
//! The sound is our copy of COALITION's outroCrescendo at a quarter of the volume.
modded class COA_RplBroadcastManager
{
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	override void RpcDo_BroadcastOutro(string winningFaction, string resultNote)
	{
		m_sOutroWinningFaction = winningFaction;
		m_sOutroResultNote = resultNote;
		AudioSystem.PlaySound("{5C2A91E0B00000F2}Sounds/SITM_OutroCrescendo.wav");
		GetGame().GetCallqueue().CallLater(OpenOutro, 2831, false);
	}
}
