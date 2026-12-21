//------------------------------------------------------------------------------------------------
//! Server: spare magazines in the cargo of the cars placed at each side's spawn point. The spawn
//! points are found by their names in the world (SpawnBlufor, SpawnOpfor, SpawnIndfor, SpawnSanta).
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_StartAmmo
{
	protected static const float CAR_RADIUS_M = 50;
	protected static const int RIFLE_MAGS_PER_CAR  = 6;
	protected static const int PISTOL_MAGS_PER_CAR = 2;
	protected static const int SANTA_MAGS_PER_CAR  = 6;

	protected static const ResourceName MAG_M16 = "{D8F2CA92583B23D3}Prefabs/Weapons/Magazines/Magazine_556x45_STANAG_30rnd_M855_M856_Last_5Tracer.et";
	protected static const ResourceName MAG_M9  = "{9C05543A503DB80E}Prefabs/Weapons/Magazines/Magazine_9x19_M9_15rnd_Ball.et";
	protected static const ResourceName MAG_PM  = "{8B853CDD11BA916E}Prefabs/Weapons/Magazines/Magazine_9x18_PM_8rnd_Ball.et";

	protected static ref array<IEntity> s_aCars = {};

	//------------------------------------------------------------------------------------------------
	//! Server: once per match.
	static void ServerFill()
	{
		if (!Replication.IsServer())
			return;

		FillAt("SpawnBlufor", MAG_M16, RIFLE_MAGS_PER_CAR, MAG_M9, PISTOL_MAGS_PER_CAR);
		FillAt("SpawnOpfor",  MAG_M16, RIFLE_MAGS_PER_CAR, MAG_M9, PISTOL_MAGS_PER_CAR);
		FillAt("SpawnIndfor", MAG_M16, RIFLE_MAGS_PER_CAR, MAG_M9, PISTOL_MAGS_PER_CAR);
		FillAt("SpawnSanta",  MAG_PM,  SANTA_MAGS_PER_CAR, "", 0);
	}

	//------------------------------------------------------------------------------------------------
	protected static void FillAt(string spawnName, ResourceName mag, int count, ResourceName secondMag, int secondCount)
	{
		IEntity spawn = GetGame().GetWorld().FindEntityByName(spawnName);
		if (!spawn)
		{
			Print(string.Format("GRAD_SITM StartAmmo: no entity named %1 in the world.", spawnName), LogLevel.WARNING);
			return;
		}

		s_aCars.Clear();
		GetGame().GetWorld().QueryEntitiesBySphere(spawn.GetOrigin(), CAR_RADIUS_M, CarCallback);

		int inserted, failed;
		foreach (IEntity car : s_aCars)
		{
			InventoryStorageManagerComponent storage = InventoryStorageManagerComponent.Cast(car.FindComponent(InventoryStorageManagerComponent));
			if (!storage)
				continue;

			for (int i = 0; i < count + secondCount; i++)
			{
				ResourceName prefab = mag;
				if (i >= count)
					prefab = secondMag;

				if (storage.TrySpawnPrefabToStorage(prefab, null, -1, EStoragePurpose.PURPOSE_DEPOSIT))
					inserted++;
				else
					failed++;
			}
		}

		Print(string.Format("GRAD_SITM StartAmmo: %1: %2 cars, %3 magazines stored, %4 did not fit.", spawnName, s_aCars.Count(), inserted, failed));
		s_aCars.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CarCallback(IEntity entity)
	{
		if (Vehicle.Cast(entity))
			s_aCars.Insert(entity);
		return true;
	}
}
