//------------------------------------------------------------------------------------------------
//! Shoots a flare straight up. Used by Santa's shout (red flare, GRAD_SITM_Assets.SHOUT_FLARE) and by
//! a dropped sack (GRAD_SITM_Assets.SACK_FLARE, falls back to the shout flare if empty).
//!
//! The prefab must be a projectile with a ProjectileMoveComponent. It is spawned FLARE_START_HEIGHT_M above the
//! position and launched upwards with GRAD_SITM_Config.SHOUT_FLARE_SPEED_COEF. Server only; the
//! projectile replicates by itself.
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_Flare
{
	protected static ref set<string> s_aWarned = new set<string>();

	//------------------------------------------------------------------------------------------------
	//! Server: shoot a flare up from pos. \param[in] shooter who "fired" it (can be null, e.g. the sack)
	//! \param[in] source name for the log
	static void Launch(ResourceName prefab, vector pos, IEntity shooter, string source)
	{
		if (!Replication.IsServer())
			return;

		if (prefab.IsEmpty())
		{
			Warn(source, "no flare prefab set (GRAD_SITM_Assets.SHOUT_FLARE / SACK_FLARE), no flare is fired.");
			return;
		}

		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			Warn(source, "the flare prefab does not load: " + prefab);
			return;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = pos + Vector(0, GRAD_SITM_Config.FLARE_START_HEIGHT_M, 0);

		IEntity flare = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		if (!flare)
		{
			Warn(source, "the flare did not spawn.");
			return;
		}

		ProjectileMoveComponent move = ProjectileMoveComponent.Cast(flare.FindComponent(ProjectileMoveComponent));
		if (move)
		{
			move.Launch(vector.Up, vector.Zero, GRAD_SITM_Config.SHOUT_FLARE_SPEED_COEF, flare, shooter, null, null, null);
			return;
		}

		// Not a projectile: use the burning flare itself, dropped from 60 m so it is seen from afar.
		Warn(source, "the flare prefab has no ProjectileMoveComponent, using the fallback flare: " + prefab);
		SCR_EntityHelper.DeleteEntityAndChildren(flare);
		if (prefab != GRAD_SITM_Assets.SHOUT_FLARE_FALLBACK)
			SpawnFallback(source, pos);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SpawnFallback(string source, vector pos)
	{
		Resource resource = Resource.Load(GRAD_SITM_Assets.SHOUT_FLARE_FALLBACK);
		if (!resource || !resource.IsValid())
		{
			Warn(source, "the fallback flare prefab does not load.");
			return;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = pos + Vector(0, GRAD_SITM_Config.FLARE_FALLBACK_HEIGHT_M, 0);
		GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	//! One warning per source and text, so a missing prefab does not fill the log.
	protected static void Warn(string source, string text)
	{
		string key = source + text;
		if (s_aWarned.Contains(key))
			return;
		s_aWarned.Insert(key);
		Print(string.Format("GRAD_SITM Flare (%1): %2", source, text), LogLevel.WARNING);
	}
}
