//------------------------------------------------------------------------------------------------
//! Ambient civilian cars dropped at random in villages (instead of only in garages).
//!
//! How a village is found: the server tries random points on the map; a point counts as a village
//! when a road is within 100 m and at least MIN_BUILDINGS houses / buildings stand within
//! BUILDING_RADIUS_M of the road point. The first car in a village cell (CELL_M square) always
//! gets a second car on a road nearby, so every village found has at least 2 cars. At most
//! MAX_PER_CELL cars per cell. Types are mixed: a shuffled bag of model families
//! (GRAD_SITM_Assets.GetParkedCarFamily), then a random colour / variant of the family.
//!
//! Server only. Runs in small batches, so it does not stall a frame. Method of the road lookup and
//! of the roadside placement as in GRAD_BC_AmbientVehicleManager (Breaking Contact).
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_AmbientVillageCars
{
	protected static ref GRAD_SITM_AmbientVillageCars s_Instance;

	protected const int BATCH_ATTEMPTS = 15;
	protected const int BATCH_DELAY_MS = 100;
	protected const int MAX_ATTEMPTS = 6000;
	protected const float ROAD_SEARCH_RADIUS_M = 100.0;
	protected const float BUILDING_RADIUS_M = 80.0;
	protected const int MIN_BUILDINGS = 6;
	protected const float CELL_M = 250.0;
	protected const int MAX_PER_CELL = 5;
	protected const float CLEARANCE_M = 2.5;
	protected const float SECOND_CAR_RANGE_M = 70.0;
	protected const int SECOND_CAR_TRIES = 8;

	protected ref array<IEntity> m_aSpawned = {};
	protected ref map<int, int> m_mCellCount = new map<int, int>();
	protected ref array<int> m_aBag = {};
	protected bool m_bStarted;
	protected int m_iAttempts;
	protected int m_iTarget;
	protected int m_iVillageCells;
	protected int m_iSingles;

	// Query helpers (callbacks cannot carry parameters).
	protected int m_iBuildingsFound;
	protected bool m_bBlocked;

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_AmbientVillageCars GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_AmbientVillageCars();
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: start dropping cars (once per match; ServerClear lets the next round start again).
	static void ServerStart()
	{
		if (!Replication.IsServer() || GRAD_SITM_Config.AMBIENT_VILLAGE_CARS <= 0)
			return;

		GetInstance().Start();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: delete the cars and stop (new round).
	static void ServerClear()
	{
		if (!Replication.IsServer() || !s_Instance)
			return;

		s_Instance.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void Start()
	{
		if (m_bStarted)
			return;

		m_bStarted = true;
		m_iAttempts = 0;
		m_iTarget = GRAD_SITM_Config.AMBIENT_VILLAGE_CARS;
		m_iVillageCells = 0;
		m_iSingles = 0;
		m_mCellCount.Clear();
		m_aBag.Clear();

		// The road network is only reachable through the AIWorld: without one no spot is ever found.
		if (!SCR_AIWorld.Cast(GetGame().GetAIWorld()))
		{
			Print("GRAD_SITM Village cars: the world has no SCR_AIWorld, so no roads and no cars. Add SCR_AIWorld_Eden.et to the world.", LogLevel.ERROR);
			m_bStarted = false;
			return;
		}

		Print(string.Format("GRAD_SITM Village cars: looking for villages, target %1 cars.", m_iTarget));
		GetGame().GetCallqueue().CallLater(Step, BATCH_DELAY_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void Clear()
	{
		GetGame().GetCallqueue().Remove(Step);
		foreach (IEntity car : m_aSpawned)
		{
			if (car)
				SCR_EntityHelper.DeleteEntityAndChildren(car);
		}
		m_aSpawned.Clear();
		m_mCellCount.Clear();
		m_bStarted = false;
	}

	//------------------------------------------------------------------------------------------------
	//! One batch of random tries.
	protected void Step()
	{
		if (!m_bStarted)
			return;

		vector mapMin, mapMax;
		GetGame().GetWorldEntity().GetWorldBounds(mapMin, mapMax);

		int tries;
		while (tries < BATCH_ATTEMPTS && m_aSpawned.Count() < m_iTarget && m_iAttempts < MAX_ATTEMPTS)
		{
			tries++;
			m_iAttempts++;
			TryVillagePoint(Vector(Math.RandomFloatInclusive(mapMin[0], mapMax[0]), 0, Math.RandomFloatInclusive(mapMin[2], mapMax[2])));
		}

		if (m_aSpawned.Count() < m_iTarget && m_iAttempts < MAX_ATTEMPTS)
		{
			GetGame().GetCallqueue().CallLater(Step, BATCH_DELAY_MS, false);
			return;
		}

		Print(string.Format("GRAD_SITM Village cars: done, %1 cars in %2 village cells (%3 with a single car), %4 tries.", m_aSpawned.Count(), m_iVillageCells, m_iSingles, m_iAttempts));
	}

	//------------------------------------------------------------------------------------------------
	protected void TryVillagePoint(vector randomPos)
	{
		vector roadPos, roadDir;
		float roadWidth;
		if (!FindRoadSpot(randomPos, ROAD_SEARCH_RADIUS_M, roadPos, roadDir, roadWidth))
			return;

		if (CountBuildings(roadPos, BUILDING_RADIUS_M, MIN_BUILDINGS) < MIN_BUILDINGS)
			return;

		int cell = CellKey(roadPos);
		int inCell;
		m_mCellCount.Find(cell, inCell);
		if (inCell >= MAX_PER_CELL)
			return;

		if (!SpawnBesideRoad(roadPos, roadDir, roadWidth))
			return;

		inCell++;
		if (inCell == 1)
		{
			m_iVillageCells++;

			// Every village gets at least a second car, on a road close to the first.
			bool second;
			for (int i = 0; i < SECOND_CAR_TRIES && !second; i++)
			{
				vector nearPos = roadPos + Vector(Math.RandomFloatInclusive(-SECOND_CAR_RANGE_M, SECOND_CAR_RANGE_M), 0, Math.RandomFloatInclusive(-SECOND_CAR_RANGE_M, SECOND_CAR_RANGE_M));
				vector roadPos2, roadDir2;
				float roadWidth2;
				if (!FindRoadSpot(nearPos, 40.0, roadPos2, roadDir2, roadWidth2))
					continue;
				if (vector.Distance(roadPos, roadPos2) < 8.0)
					continue;
				second = SpawnBesideRoad(roadPos2, roadDir2, roadWidth2);
			}

			if (second)
				inCell++;
			else
				m_iSingles++;
		}

		m_mCellCount.Set(cell, inCell);
	}

	//------------------------------------------------------------------------------------------------
	protected int CellKey(vector pos)
	{
		int cx = Math.Floor(pos[0] / CELL_M);
		int cz = Math.Floor(pos[2] / CELL_M);
		return cx * 1000 + cz;
	}

	//------------------------------------------------------------------------------------------------
	//! A point on the nearest road within radius of centre, with the road's direction and width.
	protected bool FindRoadSpot(vector centre, float radius, out vector roadPos, out vector roadDir, out float roadWidth)
	{
		SCR_AIWorld aiWorld = SCR_AIWorld.Cast(GetGame().GetAIWorld());
		if (!aiWorld)
			return false;

		RoadNetworkManager roadManager = aiWorld.GetRoadNetworkManager();
		if (!roadManager)
			return false;

		vector min = centre - Vector(radius, radius, radius);
		vector max = centre + Vector(radius, radius, radius);

		array<BaseRoad> roads = {};
		roadManager.GetRoadsInAABB(min, max, roads);
		if (roads.IsEmpty())
			return false;

		BaseRoad road = roads[0];
		array<vector> points = {};
		road.GetPoints(points);
		if (points.Count() < 2)
			return false;

		int closest;
		float closestDistance = float.MAX;
		for (int i = 0; i < points.Count(); i++)
		{
			float d = vector.DistanceSq(centre, points[i]);
			if (d < closestDistance)
			{
				closestDistance = d;
				closest = i;
			}
		}

		roadPos = points[closest];
		if (closest < points.Count() - 1)
			roadDir = vector.Direction(points[closest], points[closest + 1]);
		else
			roadDir = vector.Direction(points[closest - 1], points[closest]);
		roadDir.Normalize();
		roadWidth = road.GetWidth();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Park one car at the side of the road. False if the spot is blocked or the prefab fails.
	protected bool SpawnBesideRoad(vector roadPos, vector roadDir, float roadWidth)
	{
		vector side = roadDir * vector.Up;
		side.Normalize();
		if (Math.RandomFloat01() > 0.5)
			side = -side;

		vector pos = roadPos + side * (roadWidth * 0.5 + 2.0);
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);

		if (IsBlocked(pos))
			return false;

		ResourceName prefab = PickPrefab();
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return false;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = pos;

		IEntity car = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		if (!car)
			return false;

		// Along the road, either way round.
		vector angles = roadDir.VectorToAngles();
		if (Math.RandomFloat01() > 0.5)
			angles[0] = angles[0] + 180;
		car.SetYawPitchRoll(angles);

		// Not a full tank.
		SCR_FuelManagerComponent fuelManager = SCR_FuelManagerComponent.Cast(car.FindComponent(SCR_FuelManagerComponent));
		if (fuelManager)
		{
			array<BaseFuelNode> nodes = {};
			fuelManager.GetFuelNodesList(nodes);
			float fraction = Math.RandomFloatInclusive(0.3, 0.8);
			foreach (BaseFuelNode node : nodes)
			{
				node.SetFuel(node.GetMaxFuel() * fraction);
			}
		}

		Physics physics = car.GetPhysics();
		if (physics)
		{
			physics.SetVelocity("0 -1 0");
			physics.SetAngularVelocity("0 0 0");
		}

		m_aSpawned.Insert(car);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Different types: draw the model family from a shuffled bag (all families once, then refill),
	//! then a random variant of the family.
	protected ResourceName PickPrefab()
	{
		if (m_aBag.IsEmpty())
		{
			for (int i = 0; i < GRAD_SITM_Assets.PARKED_CAR_FAMILIES; i++)
			{
				m_aBag.Insert(i);
			}
		}

		int bagIndex = Math.RandomInt(0, m_aBag.Count());
		int family = m_aBag[bagIndex];
		m_aBag.Remove(bagIndex);

		array<ResourceName> variants = {};
		GRAD_SITM_Assets.GetParkedCarFamily(family, variants);
		return variants[Math.RandomInt(0, variants.Count())];
	}

	//------------------------------------------------------------------------------------------------
	//! Houses / buildings within radius (stops counting at stopAt).
	protected int CountBuildings(vector pos, float radius, int stopAt)
	{
		m_iBuildingsFound = 0;
		GetGame().GetWorld().QueryEntitiesBySphere(pos, radius, CountBuildingCallback, null, EQueryEntitiesFlags.STATIC);
		return m_iBuildingsFound;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CountBuildingCallback(IEntity entity)
	{
		bool isBuilding;

		SCR_MapDescriptorComponent descriptor = SCR_MapDescriptorComponent.Cast(entity.FindComponent(SCR_MapDescriptorComponent));
		if (descriptor)
		{
			EMapDescriptorType type = descriptor.GetBaseType();
			if (type == EMapDescriptorType.MDT_HOUSE || type == EMapDescriptorType.MDT_BUILDING || type == EMapDescriptorType.MDT_HOTEL)
				isBuilding = true;
		}

		if (!isBuilding)
		{
			// No map descriptor: go by the prefab folder.
			EntityPrefabData prefabData = entity.GetPrefabData();
			if (prefabData)
			{
				string prefabName = prefabData.GetPrefabName();
				if (prefabName.Contains("/Houses/") || prefabName.Contains("/Commercial/") || prefabName.Contains("/Industrial/"))
					isBuilding = true;
			}
		}

		if (isBuilding)
			m_iBuildingsFound++;

		return m_iBuildingsFound < MIN_BUILDINGS;
	}

	//------------------------------------------------------------------------------------------------
	//! Something with physics (trees, walls, other cars) within the clearance radius?
	protected bool IsBlocked(vector pos)
	{
		m_bBlocked = false;
		GetGame().GetWorld().QueryEntitiesBySphere(pos + "0 1.0 0", CLEARANCE_M, BlockedCallback, null, EQueryEntitiesFlags.ALL);
		return m_bBlocked;
	}

	//------------------------------------------------------------------------------------------------
	protected bool BlockedCallback(IEntity entity)
	{
		if (entity.GetPhysics())
		{
			m_bBlocked = true;
			return false;
		}
		return true;
	}
}
