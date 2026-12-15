class ZC_SetupRules
{
	static ZC_SpawnBaseComponent GetBase(SCR_EditableEntityComponent entity)
	{
		if (!entity || !entity.GetOwner())
			return null;

		return ZC_SpawnBaseComponent.Cast(entity.GetOwner().FindComponent(ZC_SpawnBaseComponent));
	}

	static ZC_CaptureZone GetZone(SCR_EditableEntityComponent entity)
	{
		if (!entity)
			return null;

		return ZC_CaptureZone.Cast(entity.GetOwner());
	}

	static bool IsSetupObject(SCR_EditableEntityComponent entity)
	{
		return GetBase(entity) != null || GetZone(entity) != null;
	}

	static bool CanEditSetupObject(int playerId, SCR_EditableEntityComponent entity, out string reason)
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (!match || match.GetState() != ZC_EMatchState.SETUP)
		{
			reason = "Bases and zones are locked once the match has started";
			return false;
		}

		ZC_SpawnBaseComponent base = GetBase(entity);
		if (base && base.GetFactionKey() != ZC_SideAssignmentComponent.GetPlayerSide(playerId))
		{
			reason = "You can only change your own base";
			return false;
		}

		if (GetZone(entity) && !match.IsHost(playerId))
		{
			reason = "Only the host can change zones";
			return false;
		}

		return true;
	}

	static bool IsLayoutValid(out string reason)
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (!match)
			return true;

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			FactionKey side = ZC_SideAssignmentComponent.GetPlayerSide(playerId);
			if (!side.IsEmpty() && !ZC_SpawnBaseComponent.HasBase(side))
			{
				reason = string.Format("%1 has not placed a base yet", side);
				return false;
			}
		}

		array<ZC_CaptureZone> zones = {};
		ZC_CaptureZone.GetZones(zones);
		if (zones.Count() < match.GetMinZones())
		{
			reason = string.Format("At least %1 zone(s) are needed", match.GetMinZones());
			return false;
		}

		return IsLayoutValidWith(null, vector.Zero, reason);
	}

	static bool IsNewBaseValid(FactionKey side, vector position, out string reason)
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (!match)
			return true;

		array<ZC_SpawnBaseComponent> bases = {};
		ZC_SpawnBaseComponent.GetBases(bases);
		foreach (ZC_SpawnBaseComponent base : bases)
		{
			if (base.GetFactionKey() != side && vector.DistanceSqXZ(base.GetOwner().GetOrigin(), position) < match.GetMinBaseDistance() * match.GetMinBaseDistance())
			{
				reason = string.Format("Bases must be at least %1 m apart", match.GetMinBaseDistance());
				return false;
			}
		}

		array<ZC_CaptureZone> zones = {};
		ZC_CaptureZone.GetZones(zones);
		foreach (ZC_CaptureZone zone : zones)
		{
			if (vector.DistanceSqXZ(zone.GetOrigin(), position) < match.GetMinBaseZoneDistance() * match.GetMinBaseZoneDistance())
			{
				reason = string.Format("Zones must be at least %1 m from a base", match.GetMinBaseZoneDistance());
				return false;
			}
		}

		return true;
	}

	static bool IsLayoutValidWith(IEntity moved, vector movedPosition, out string reason, int zoneCountChange = 0)
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (!match)
			return true;

		array<ZC_SpawnBaseComponent> bases = {};
		ZC_SpawnBaseComponent.GetBases(bases);

		array<ZC_CaptureZone> zones = {};
		ZC_CaptureZone.GetZones(zones);

		int zoneCount = zones.Count() + zoneCountChange;
		if (zoneCountChange > 0 && zoneCount > match.GetMaxZones())
		{
			reason = string.Format("At most %1 zones are allowed", match.GetMaxZones());
			return false;
		}

		float minBaseDistanceSq = match.GetMinBaseDistance() * match.GetMinBaseDistance();
		float minZoneDistanceSq = match.GetMinBaseZoneDistance() * match.GetMinBaseZoneDistance();

		foreach (int i, ZC_SpawnBaseComponent base : bases)
		{
			vector basePosition = GetPosition(base.GetOwner(), moved, movedPosition);

			for (int j = i + 1; j < bases.Count(); j++)
			{
				if (vector.DistanceSqXZ(basePosition, GetPosition(bases[j].GetOwner(), moved, movedPosition)) < minBaseDistanceSq)
				{
					reason = string.Format("Bases must be at least %1 m apart", match.GetMinBaseDistance());
					return false;
				}
			}

			foreach (ZC_CaptureZone zone : zones)
			{
				if (vector.DistanceSqXZ(basePosition, GetPosition(zone, moved, movedPosition)) < minZoneDistanceSq)
				{
					reason = string.Format("Zones must be at least %1 m from a base", match.GetMinBaseZoneDistance());
					return false;
				}
			}

			if (zoneCountChange > 0 && !moved && vector.DistanceSqXZ(basePosition, movedPosition) < minZoneDistanceSq)
			{
				reason = string.Format("Zones must be at least %1 m from a base", match.GetMinBaseZoneDistance());
				return false;
			}
		}

		return true;
	}

	protected static vector GetPosition(IEntity entity, IEntity moved, vector movedPosition)
	{
		if (moved && entity == moved)
			return movedPosition;

		return entity.GetOrigin();
	}
}
