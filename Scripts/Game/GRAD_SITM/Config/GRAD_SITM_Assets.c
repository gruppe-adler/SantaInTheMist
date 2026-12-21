//------------------------------------------------------------------------------------------------
//! Resource names of every outside asset the mode uses, in one place. Prefabs reference them
//! directly where the .et needs them; scripts that spawn things read them from here.
//!
//! Dependencies needed: Christmas Asset Pack, Christmas Hat, Christmas Elf Clothing, Christmas
//! Trees (Asset Pack needs it), Winter Everon.
class GRAD_SITM_Assets
{
	// --- Sack and deliveries -------------------------------------------------------------------
	static const ResourceName SACK            = "{81C4C1CAA8FEFC37}Prefabs/Props/Civilian/SantasSack.et";   //!< the base model
	//! Santa's beard (Santa mod), worn in the mod's facewear slot.
	static const ResourceName SANTA_BEARD     = "{9B47DB56844972C7}PrefabsEditable/J611/Santa/E_J611_SantaBeard.et";
	static const ResourceName SACK_PREFAB     = "{B8B4D3CF33B50A1D}Prefabs/GRAD_SITM_Sack.et";               //!< ours, with the sack component. This is what gets spawned.
	// Santa's shout sounds (Sounds/Santa_*.acp, made from the six recordings: santa_hoho_1..3, santa_hoho_release,
	// santa_suppress_1..2). One audio project per loudness tier (volume and dullness baked into the sample).
	static const ResourceName SACK_FLARE  = "";   //!< prefab of the flare a dropped sack shoots every 20 s; empty = the shout flare
	//! Red 40 mm flare (M126A1 star parachute, red). Found in the game's resource database; if it is not a
	//! launchable projectile, GRAD_SITM_Flare falls back to SHOUT_FLARE_FALLBACK (the burning red flare
	//! itself, dropped FLARE_FALLBACK_HEIGHT_M above the shooter).
	static const ResourceName SHOUT_FLARE = "{E040195686DD8623}Prefabs/Weapons/Ammo/FlareEffect_40mm_M126A1_Red.et";
	static const ResourceName SHOUT_FLARE_FALLBACK = "{756231FF84F158A4}Prefabs/Weapons/Flares/FlareStarParachute_M126A1_red.et";   //!< prefab of the red flare projectile Santa fires on every loud shout; set it, empty = no flare

	//! Santa's shout sound. kind 0 = HO HO HO (regular and on purpose, variant 0..2), 1 = release after holding back.
	//! tier 0 = near, 1 = mid, 2 = far.
	static void GetShoutSound(int kind, int variant, int tier, out ResourceName project, out string eventName)
	{
		if (kind == 0 && variant == 0 && tier == 0)
		{
			project = "{5C2A91E0A0000001}Sounds/Santa_HoHo1_Near.acp";
			eventName = "SITM_HoHo1_Near";
			return;
		}
		if (kind == 0 && variant == 1 && tier == 0)
		{
			project = "{5C2A91E0A0000004}Sounds/Santa_HoHo2_Near.acp";
			eventName = "SITM_HoHo2_Near";
			return;
		}
		if (kind == 0 && variant == 2 && tier == 0)
		{
			project = "{5C2A91E0A0000007}Sounds/Santa_HoHo3_Near.acp";
			eventName = "SITM_HoHo3_Near";
			return;
		}
		if (kind == 1 && tier == 0)
		{
			project = "{5C2A91E0A000000A}Sounds/Santa_Release_Near.acp";
			eventName = "SITM_Release_Near";
			return;
		}
		if (kind == 0 && variant == 0 && tier == 1)
		{
			project = "{5C2A91E0A0000002}Sounds/Santa_HoHo1_Mid.acp";
			eventName = "SITM_HoHo1_Mid";
			return;
		}
		if (kind == 0 && variant == 1 && tier == 1)
		{
			project = "{5C2A91E0A0000005}Sounds/Santa_HoHo2_Mid.acp";
			eventName = "SITM_HoHo2_Mid";
			return;
		}
		if (kind == 0 && variant == 2 && tier == 1)
		{
			project = "{5C2A91E0A0000008}Sounds/Santa_HoHo3_Mid.acp";
			eventName = "SITM_HoHo3_Mid";
			return;
		}
		if (kind == 1 && tier == 1)
		{
			project = "{5C2A91E0A000000B}Sounds/Santa_Release_Mid.acp";
			eventName = "SITM_Release_Mid";
			return;
		}
		if (kind == 0 && variant == 0 && tier == 2)
		{
			project = "{5C2A91E0A0000003}Sounds/Santa_HoHo1_Far.acp";
			eventName = "SITM_HoHo1_Far";
			return;
		}
		if (kind == 0 && variant == 1 && tier == 2)
		{
			project = "{5C2A91E0A0000006}Sounds/Santa_HoHo2_Far.acp";
			eventName = "SITM_HoHo2_Far";
			return;
		}
		if (kind == 0 && variant == 2 && tier == 2)
		{
			project = "{5C2A91E0A0000009}Sounds/Santa_HoHo3_Far.acp";
			eventName = "SITM_HoHo3_Far";
			return;
		}
		if (kind == 1 && tier == 2)
		{
			project = "{5C2A91E0A000000C}Sounds/Santa_Release_Far.acp";
			eventName = "SITM_Release_Far";
			return;
		}
		project = "";
		eventName = "";
	}

	//! The sound of holding the shout back (played when Santa presses the key, audible close by). variant 0..1.
	static void GetSuppressSound(int variant, out ResourceName project, out string eventName)
	{
		if (variant == 0)
		{
			project = "{5C2A91E0A000000D}Sounds/Santa_Suppress1.acp";
			eventName = "SITM_Suppress1";
			return;
		}
		project = "{5C2A91E0A000000E}Sounds/Santa_Suppress2.acp";
		eventName = "SITM_Suppress2";
	}

	static const ResourceName DELIVERY_STALL  = "{FB94BD14D9992F8D}Prefabs/Structures/Christmas_Market/Market_Stall_01.et";

	// --- Outfits -------------------------------------------------------------------------------
	static const ResourceName HAT_SANTA       = "{967F4CE563FD2853}Prefabs/Characters/HeadGear/Hat_Knitted_01/Hat_Christmas_MC.et";
	static const ResourceName HAT_ELF         = "{0EF3C8357D0C18CD}Prefabs/Characters/HeadGear/Hat_Knitted_01/Hat_Christmas_Elf_MC.et";
	static const ResourceName ELF_GLOVES      = "{142B65A8E996FCBD}Prefabs/Characters/Elf/Elf_Gloves_FitTest.et";
	static const ResourceName ELF_TROUSERS    = "{27AB5C5F446DB125}Prefabs/Characters/Elf/Elf_Trousers_FitTest.et";
	static const ResourceName ELF_TUNIC       = "{DFD707F618AEECC7}Prefabs/Characters/Elf/Elf_Tunic_FitTest.et";
	static const ResourceName SANTA_JACKET    = "{690819A92A3A8D14}Prefabs/Characters/Uniforms/Jacket_Raincoat_01/Jacket_Raincoat_01_orange.et";   //!< stand-in until a real Santa suit exists

	// --- Team cars: all T601, so equal speed. Colours are for telling the teams apart ----------
	static const ResourceName CAR_SANTA       = "{54483CA4A26F8632}Prefabs/Vehicles/Wheeled/T601/T601_white.et";
	static const ResourceName CAR_SPECIAL_FORCES = "{9A40C9D2689EE151}Prefabs/Vehicles/Wheeled/T601/T601_green.et";
	static const ResourceName CAR_MAFIA       = "{F69FB3BEBCF96315}Prefabs/Vehicles/Wheeled/T601/T601_grey.et";
	static const ResourceName CAR_REBELS      = "{D6D6234A989BE564}Prefabs/Vehicles/Wheeled/T601/T601_orange.et";

	//------------------------------------------------------------------------------------------------
	//! Presents left behind at delivered points as visible proof (cut first if short on time).
	static void GetPresents(notnull out array<ResourceName> presents)
	{
		presents.Clear();
		presents.Insert("{EA98ADC198992F4C}Prefabs/Props/Christmas_Presents/Christmas_Present_01.et");
		presents.Insert("{D506F49764BE1F21}Prefabs/Props/Christmas_Presents/Christmas_Present_02.et");
		presents.Insert("{309AB86E685B884A}Prefabs/Props/Christmas_Presents/Christmas_Present_03.et");
		presents.Insert("{0DAE9D561D37017D}Prefabs/Props/Christmas_Presents/Christmas_Present_04.et");
		presents.Insert("{E832D1AF11D29616}Prefabs/Props/Christmas_Presents/Christmas_Present_05.et");
		presents.Insert("{8466E54FAD161938}Prefabs/Props/Christmas_Presents/Christmas_Present_06.et");
		presents.Insert("{61FAA9B6A1F38E53}Prefabs/Props/Christmas_Presents/Christmas_Present_07.et");
	}

	//------------------------------------------------------------------------------------------------
	static const int SONG_COUNT = 3;

	//------------------------------------------------------------------------------------------------
	//! The Christmas songs played at the delivery huts (song 0..SONG_COUNT-1): looping, 3D, audible about
	//! 300 m (Sounds/Music/Santa_SongN.acp, event SITM_SongN). Peace of Christmas, Room by the Fire,
	//! More Than Santa Knows.
	static void GetSongSound(int song, out ResourceName project, out string eventName)
	{
		switch (song)
		{
			case 0:
				project = "{5C2A91E0A0000010}Sounds/Music/Santa_Song1.acp";
				eventName = "SITM_Song1";
				break;
			case 1:
				project = "{5C2A91E0A0000011}Sounds/Music/Santa_Song2.acp";
				eventName = "SITM_Song2";
				break;
			default:
				project = "{5C2A91E0A0000012}Sounds/Music/Santa_Song3.acp";
				eventName = "SITM_Song3";
				break;
		}
	}

	static const int PARKED_CAR_FAMILIES = 6;

	//------------------------------------------------------------------------------------------------
	//! The parked cars grouped by model (family 0..PARKED_CAR_FAMILIES-1), so the village spawner can
	//! make sure different types of vehicles appear: a family is picked first, then a variant (colour).
	static void GetParkedCarFamily(int family, notnull out array<ResourceName> cars)
	{
		cars.Clear();
		switch (family)
		{
			case 0:
				cars.Insert("{128253A267BE9424}Prefabs/Vehicles/Wheeled/S105/S105_randomized.et");
				break;
			case 1:
				cars.Insert("{5729759DD092B0F7}Prefabs/Vehicles/Wheeled/S1203/S1203_cargo_randomized.et");
				cars.Insert("{49C909AFD66E90A1}Prefabs/Vehicles/Wheeled/S1203/S1203_transport_randomized.et");
				break;
			case 2:
				cars.Insert("{767D49C35F87DC1A}Prefabs/Vehicles/Wheeled/UAZ452/UAZ452_cargo_CIV_randomized.et");
				break;
			case 3:
				cars.Insert("{5E696DD4888CE406}Prefabs/Vehicles/Wheeled/V2101/V2101_beige.et");
				cars.Insert("{1846AF973412368A}Prefabs/Vehicles/Wheeled/V2101/V2101_darkBlue.et");
				cars.Insert("{1B416443AC87C8C2}Prefabs/Vehicles/Wheeled/V2101/V2101_darkRed.et");
				cars.Insert("{1B416443AC87C8C1}Prefabs/Vehicles/Wheeled/V2101/V2101_green.et");
				cars.Insert("{6F97E3363DB4BC2E}Prefabs/Vehicles/Wheeled/V2101/V2101_lightBlue.et");
				cars.Insert("{4477ED1B4762DFCB}Prefabs/Vehicles/Wheeled/V2101/V2101_lightGreen.et");
				cars.Insert("{1689340AD95AE7F4}Prefabs/Vehicles/Wheeled/V2101/V2101_red.et");
				cars.Insert("{AE99BC6F557A648F}Prefabs/Vehicles/Wheeled/V2101/V2101_white.et");
				cars.Insert("{02582024FDD52845}Prefabs/Vehicles/Wheeled/V2101/V2101_yellow.et");
				break;
			case 4:
				cars.Insert("{6303FEB76E4B719A}Prefabs/Vehicles/Wheeled/T601/T601_beige.et");
				cars.Insert("{18DB666895492297}Prefabs/Vehicles/Wheeled/T601/T601_blue.et");
				cars.Insert("{99EAA21F54EFE595}Prefabs/Vehicles/Wheeled/T601/T601_beige_twoTone.et");
				cars.Insert("{4A5D95F81DBAC29F}Prefabs/Vehicles/Wheeled/T601/T601_blue_twoTone.et");
				cars.Insert("{F185576106FA87E7}Prefabs/Vehicles/Wheeled/T601/T601_orange_twoTone.et");
				break;
			case 5:
				cars.Insert("{57A441224AC02CF3}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_covered_CIV_Randomized.et");
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Parked civilian cars around the delivery area, random pick per spot (proposed, cut early).
	static void GetParkedCars(notnull out array<ResourceName> cars)
	{
		cars.Clear();
		cars.Insert("{128253A267BE9424}Prefabs/Vehicles/Wheeled/S105/S105_randomized.et");
		cars.Insert("{5729759DD092B0F7}Prefabs/Vehicles/Wheeled/S1203/S1203_cargo_randomized.et");
		cars.Insert("{767D49C35F87DC1A}Prefabs/Vehicles/Wheeled/UAZ452/UAZ452_cargo_CIV_randomized.et");
		cars.Insert("{5E696DD4888CE406}Prefabs/Vehicles/Wheeled/V2101/V2101_beige.et");
		cars.Insert("{1846AF973412368A}Prefabs/Vehicles/Wheeled/V2101/V2101_darkBlue.et");
		cars.Insert("{1B416443AC87C8C2}Prefabs/Vehicles/Wheeled/V2101/V2101_darkRed.et");
		cars.Insert("{1B416443AC87C8C1}Prefabs/Vehicles/Wheeled/V2101/V2101_green.et");
		cars.Insert("{6F97E3363DB4BC2E}Prefabs/Vehicles/Wheeled/V2101/V2101_lightBlue.et");
		cars.Insert("{4477ED1B4762DFCB}Prefabs/Vehicles/Wheeled/V2101/V2101_lightGreen.et");
		cars.Insert("{1689340AD95AE7F4}Prefabs/Vehicles/Wheeled/V2101/V2101_red.et");
		cars.Insert("{AE99BC6F557A648F}Prefabs/Vehicles/Wheeled/V2101/V2101_white.et");
		cars.Insert("{02582024FDD52845}Prefabs/Vehicles/Wheeled/V2101/V2101_yellow.et");
		cars.Insert("{6303FEB76E4B719A}Prefabs/Vehicles/Wheeled/T601/T601_beige.et");
		cars.Insert("{18DB666895492297}Prefabs/Vehicles/Wheeled/T601/T601_blue.et");
		cars.Insert("{99EAA21F54EFE595}Prefabs/Vehicles/Wheeled/T601/T601_beige_twoTone.et");
		cars.Insert("{4A5D95F81DBAC29F}Prefabs/Vehicles/Wheeled/T601/T601_blue_twoTone.et");
		cars.Insert("{F185576106FA87E7}Prefabs/Vehicles/Wheeled/T601/T601_orange_twoTone.et");
	}
}
