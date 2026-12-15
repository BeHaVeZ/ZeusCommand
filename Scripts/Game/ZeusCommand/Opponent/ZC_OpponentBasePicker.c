class ZC_OpponentBasePicker
{
	protected static const int ANGLE_STEP = 15;
	protected static const float MAX_SLOPE_NORMAL_Y = 0.95;
	protected static const float CLEARANCE_RADIUS = 4;
	protected static const float LAND_CHECK_RADIUS = 100;
	protected static const int LAND_CHECKS = 8;
	protected static const int MIN_LAND_CHECKS = 7;

	static bool FindPosition(FactionKey side, out vector position)
	{
		array<ZC_CaptureZone> zones = {};
		ZC_CaptureZone.GetZones(zones);
		array<ZC_SpawnBaseComponent> bases = {};
		ZC_SpawnBaseComponent.GetBases(bases);
		if (zones.IsEmpty() || bases.IsEmpty())
			return false;

		vector zoneCenter;
		foreach (ZC_CaptureZone zone : zones)
		{
			zoneCenter += zone.GetOrigin();
		}
		zoneCenter = zoneCenter * (1.0 / zones.Count());

		vector enemyBase = bases[0].GetOwner().GetOrigin();
		float fairDistance = GetNearestZoneDistance(zones, enemyBase);
		vector away = zoneCenter - enemyBase;
		float awayAngle = Math.Atan2(away[2], away[0]);
		float radius = Math.Max(vector.DistanceXZ(zoneCenter, enemyBase), 500);

		array<float> scales = {1.0, 1.2, 0.8, 1.5, 0.6, 2.0};
		float bestScore = float.MAX;
		bool found;

		for (int step = 0; step <= 180 / ANGLE_STEP; step++)
		{
			for (int direction = -1; direction <= 1; direction += 2)
			{
				float angle = awayAngle + direction * step * ANGLE_STEP * Math.DEG2RAD;
				foreach (float scale : scales)
				{
					vector candidate = zoneCenter + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * (radius * scale);
					float score = Math.AbsFloat(GetNearestZoneDistance(zones, candidate) - fairDistance) + step * ANGLE_STEP * 5;
					if (score >= bestScore || !IsUsable(side, candidate))
						continue;

					position = candidate;
					bestScore = score;
					found = true;
				}
			}
		}
		return found;
	}

	protected static float GetNearestZoneDistance(array<ZC_CaptureZone> zones, vector position)
	{
		float nearest = float.MAX;
		foreach (ZC_CaptureZone zone : zones)
		{
			nearest = Math.Min(nearest, vector.DistanceXZ(zone.GetOrigin(), position));
		}
		return nearest;
	}

	protected static bool IsUsable(FactionKey side, inout vector position)
	{
		BaseWorld world = GetGame().GetWorld();
		vector worldMin, worldMax;
		world.GetBoundBox(worldMin, worldMax);
		if (position[0] < worldMin[0] + LAND_CHECK_RADIUS || position[2] < worldMin[2] + LAND_CHECK_RADIUS)
			return false;

		if (position[0] > worldMax[0] - LAND_CHECK_RADIUS || position[2] > worldMax[2] - LAND_CHECK_RADIUS)
			return false;

		if (!IsOnLand(world, position))
			return false;

		vector freePosition;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(freePosition, position, 40, CLEARANCE_RADIUS, 3))
			return false;

		vector normal = SCR_TerrainHelper.GetTerrainNormal(freePosition, world);
		if (normal[1] < MAX_SLOPE_NORMAL_Y)
			return false;

		string reason;
		if (!ZC_SetupRules.IsNewBaseValid(side, freePosition, reason))
			return false;

		position = freePosition;
		return true;
	}

	protected static bool IsOnLand(BaseWorld world, vector position)
	{
		float minHeight = world.GetOceanBaseHeight() + 1;
		if (world.GetSurfaceY(position[0], position[2]) < minHeight)
			return false;

		int land;
		for (int i = 0; i < LAND_CHECKS; i++)
		{
			float angle = Math.PI2 * i / LAND_CHECKS;
			if (world.GetSurfaceY(position[0] + Math.Cos(angle) * LAND_CHECK_RADIUS, position[2] + Math.Sin(angle) * LAND_CHECK_RADIUS) >= minHeight)
				land++;
		}
		return land >= MIN_LAND_CHECKS;
	}
}
