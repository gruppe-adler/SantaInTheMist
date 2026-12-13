//------------------------------------------------------------------------------------------------
class GRAD_SITM_AmbientCarSpotComponentClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! A parking spot for one ambient civilian car (optional, on top of the cars that
//! GRAD_SITM_AmbientVillageCars drops at random in villages). Place the prefab GRAD_SITM_AmbientCarSpot
//! in the world, e.g. inside garages (on the garage floor, rotated the way the car should face).
//! At the head start the server spawns one random car from GRAD_SITM_Assets.GetParkedCars() on every
//! spot. The cars are normal vehicles: unlocked with fuel as the prefab defines them.
//!
//! The marker entity itself stays in the world, invisible in game. Cut early if short on time.
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_AmbientCarSpotComponent : ScriptComponent
{
	protected static ref array<GRAD_SITM_AmbientCarSpotComponent> s_aSpots = {};
	protected static ref array<IEntity> s_aSpawned = {};

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		s_aSpots.Insert(this);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		s_aSpots.RemoveItem(this);
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: spawn one random car on every placed spot. Spawning twice without ServerClear first
	//! does nothing (a match spawns its cars once).
	static void ServerSpawnAll()
	{
		if (!Replication.IsServer() || !GRAD_SITM_Config.AMBIENT_CARS_ENABLED)
			return;

		// Cars dropped at random in villages (the garage spots below are optional on top of that).
		GRAD_SITM_AmbientVillageCars.ServerStart();

		if (!s_aSpawned.IsEmpty())
			return;

		array<ResourceName> cars = {};
		GRAD_SITM_Assets.GetParkedCars(cars);
		if (cars.IsEmpty())
			return;

		int spawned;
		foreach (GRAD_SITM_AmbientCarSpotComponent spot : s_aSpots)
		{
			IEntity car = spot.SpawnOne(cars[Math.RandomInt(0, cars.Count())]);
			if (car)
			{
				s_aSpawned.Insert(car);
				spawned++;
			}
		}

		Print(string.Format("GRAD_SITM: %1 of %2 ambient cars spawned.", spawned, s_aSpots.Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: remove the spawned cars (new round).
	static void ServerClear()
	{
		if (!Replication.IsServer())
			return;

		GRAD_SITM_AmbientVillageCars.ServerClear();

		foreach (IEntity car : s_aSpawned)
		{
			if (car)
				SCR_EntityHelper.DeleteEntityAndChildren(car);
		}
		s_aSpawned.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity SpawnOne(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			Print("GRAD_SITM: ambient car prefab does not load: " + prefab, LogLevel.WARNING);
			return null;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		GetOwner().GetWorldTransform(params.Transform);

		// A spot that sits below the terrain would put the car underground. Lift it to the ground.
		// A spot above the terrain (the floor of a garage) keeps its height.
		float groundY = GetGame().GetWorld().GetSurfaceY(params.Transform[3][0], params.Transform[3][2]);
		if (params.Transform[3][1] < groundY + 0.2)
			params.Transform[3][1] = groundY + 0.2;

		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}
}
