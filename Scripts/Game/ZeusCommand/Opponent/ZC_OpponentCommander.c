class ZC_OpponentSquad
{
	SCR_AIGroup m_Group;
	ZC_CaptureZone m_Zone;
	AIWaypoint m_Waypoint;
	bool m_bGuard;
	bool m_bAssigned;
	bool m_bArrived;
	float m_fBoughtTime;
	int m_iFullStrength;

	bool IsActive()
	{
		return m_Group && m_Group.GetAgentsCount() > 0;
	}

	bool IsWeak()
	{
		return IsActive() && m_Group.GetAgentsCount() * 2 <= m_iFullStrength;
	}
}

class ZC_OpponentCommander
{
	protected static const ResourceName GUARD_WAYPOINT = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	protected static const ResourceName ATTACK_WAYPOINT = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	protected static const float GUARD_RADIUS = 40;
	protected static const float ATTACK_RADIUS = 60;
	protected static const float SPAWN_TIMEOUT_MS = 60000;

	protected FactionKey m_sSide;
	protected ZC_OpponentDifficultySettings m_Settings;
	protected ref array<ResourceName> m_aPrefabs = {};
	protected ref array<int> m_aWeights = {};
	protected ref map<ResourceName, int> m_mCosts = new map<ResourceName, int>();
	protected ref array<ref ZC_OpponentSquad> m_aSquads = {};
	protected ResourceName m_sNextPurchase;
	protected float m_fNextThink;

	void ZC_OpponentCommander(FactionKey side, ZC_OpponentDifficultySettings settings, array<ref ZC_OpponentSquadEntry> squads)
	{
		m_sSide = side;
		m_Settings = settings;

		if (!squads)
			return;

		foreach (ZC_OpponentSquadEntry entry : squads)
		{
			RegisterPurchase(entry);
		}

		if (m_aPrefabs.IsEmpty())
			Print("[ZC] The opponent has no squads to buy for " + side + ".", LogLevel.WARNING);
	}

	void Update()
	{
		float time = GetGame().GetWorld().GetWorldTime();
		if (time < m_fNextThink)
			return;

		m_fNextThink = time + m_Settings.m_fThinkInterval * 1000;

		RefreshSquads(time);
		AssignOrders();
		TryBuySquad(time);
	}

	// Otherwise a player taking over the side would have to wait for these orders to finish.
	void Release()
	{
		foreach (ZC_OpponentSquad squad : m_aSquads)
		{
			if (squad.m_Group)
				ClearOrders(squad.m_Group);
		}
		m_aSquads.Clear();
	}

	protected void RegisterPurchase(ZC_OpponentSquadEntry entry)
	{
		if (entry.m_iWeight <= 0)
			return;

		Resource resource = Resource.Load(entry.m_sPrefab);
		if (!resource || !resource.IsValid())
			return;

		IEntityComponentSource source = SCR_EditableEntityComponentClass.GetEditableEntitySource(resource);
		if (!source)
			return;

		SCR_EditableEntityUIInfo info = SCR_EditableEntityComponentClass.GetInfo(source);
		if (!info || info.GetFactionKey() != m_sSide)
			return;

		ZC_SideBudgetComponent budget = ZC_SideBudgetComponent.GetForFaction(m_sSide);
		if (!budget)
			return;

		array<ref SCR_EntityBudgetValue> groupCosts = {};
		SCR_EditableEntityComponentClass.GetEntitySourceBudgetCost(source, groupCosts);
		array<ref SCR_EntityBudgetValue> memberCosts = {};
		SCR_EditableEntityComponentClass.GetEntitySourceChildrenBudgetCosts(source, memberCosts);

		int cost = budget.ComputeCost(groupCosts) + budget.ComputeCost(memberCosts);
		if (cost <= 0)
			return;

		m_aPrefabs.Insert(entry.m_sPrefab);
		m_aWeights.Insert(entry.m_iWeight);
		m_mCosts.Set(entry.m_sPrefab, cost);
	}

	protected void RefreshSquads(float time)
	{
		for (int i = m_aSquads.Count() - 1; i >= 0; i--)
		{
			ZC_OpponentSquad squad = m_aSquads[i];
			if (squad.IsActive())
			{
				squad.m_bArrived = true;
				squad.m_iFullStrength = Math.Max(squad.m_iFullStrength, squad.m_Group.GetAgentsCount());
				ApplySkill(squad.m_Group);
				continue;
			}

			if (squad.m_Group && !squad.m_bArrived && time - squad.m_fBoughtTime < SPAWN_TIMEOUT_MS)
				continue;

			if (squad.m_Waypoint)
				SCR_EntityHelper.DeleteEntityAndChildren(squad.m_Waypoint);

			m_aSquads.Remove(i);
		}

		AdoptSquads();
	}

	// Squads a player left behind on this side keep fighting.
	protected void AdoptSquads()
	{
		AIWorld aiWorld = GetGame().GetAIWorld();
		if (!aiWorld)
			return;

		array<AIAgent> agents = {};
		aiWorld.GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_AIGroup group = SCR_AIGroup.Cast(agent);
			if (!group && agent)
				group = SCR_AIGroup.Cast(agent.GetParentGroup());

			if (!group || group.GetAgentsCount() == 0 || IsKnown(group))
				continue;

			Faction faction = group.GetFaction();
			if (!faction || faction.GetFactionKey() != m_sSide)
				continue;

			ZC_OpponentSquad squad = new ZC_OpponentSquad();
			squad.m_Group = group;
			squad.m_bArrived = true;
			squad.m_iFullStrength = group.GetAgentsCount();
			m_aSquads.Insert(squad);
		}
	}

	protected bool IsKnown(SCR_AIGroup group)
	{
		foreach (ZC_OpponentSquad squad : m_aSquads)
		{
			if (squad.m_Group == group)
				return true;
		}
		return false;
	}

	protected void ApplySkill(SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity soldier = agent.GetControlledEntity();
			if (!soldier)
				continue;

			SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(soldier.FindComponent(SCR_AICombatComponent));
			if (combat)
				combat.SetAISkill(m_Settings.m_eSkill);
		}
	}

	protected void AssignOrders()
	{
		int freeSquads;
		foreach (ZC_OpponentSquad squad : m_aSquads)
		{
			squad.m_bAssigned = !squad.IsActive();
			if (!squad.m_bAssigned)
				freeSquads++;
		}

		array<ZC_CaptureZone> threatenedZones = {};
		array<ZC_CaptureZone> ownZones = {};
		array<ZC_CaptureZone> neutralZones = {};
		array<ZC_CaptureZone> hostileZones = {};
		SortZones(threatenedZones, ownZones, neutralZones, hostileZones);

		int guards = freeSquads / 2;
		foreach (ZC_CaptureZone ownedZone : ownZones)
		{
			if (guards <= 0)
				break;

			if (SendNearestSquad(ownedZone, true))
			{
				guards--;
				freeSquads--;
			}
		}

		foreach (ZC_CaptureZone threatenedZone : threatenedZones)
		{
			freeSquads -= SendSquads(threatenedZone, m_Settings.m_iSquadsPerAttack);
		}

		foreach (ZC_CaptureZone neutralZone : neutralZones)
		{
			freeSquads -= SendSquads(neutralZone, 1);
		}

		int fronts = m_Settings.m_iFronts;
		foreach (ZC_CaptureZone hostileZone : hostileZones)
		{
			if (fronts <= 0)
				break;

			fronts--;

			bool canAttack = freeSquads >= m_Settings.m_iSquadsPerAttack;
			if (canAttack || IsAttacking(hostileZone) || IsArmyFull())
				freeSquads -= SendSquads(hostileZone, m_Settings.m_iSquadsPerAttack);
		}

		if (IsArmyFull() && m_Settings.m_iSquadsPerAttack > 1 && !hostileZones.IsEmpty())
			freeSquads -= SendSquads(hostileZones[0], freeSquads);

		for (int i = 0; freeSquads > 0 && !ownZones.IsEmpty(); i++)
		{
			if (!SendNearestSquad(ownZones[i % ownZones.Count()], true))
				break;

			freeSquads--;
		}
	}

	protected void SortZones(array<ZC_CaptureZone> threatenedZones, array<ZC_CaptureZone> ownZones, array<ZC_CaptureZone> neutralZones, array<ZC_CaptureZone> hostileZones)
	{
		array<ZC_CaptureZone> zones = {};
		ZC_CaptureZone.GetZones(zones);
		vector basePosition = GetBasePosition();

		while (!zones.IsEmpty())
		{
			int nearest = 0;
			for (int i = 1; i < zones.Count(); i++)
			{
				if (vector.DistanceSqXZ(zones[i].GetOrigin(), basePosition) < vector.DistanceSqXZ(zones[nearest].GetOrigin(), basePosition))
					nearest = i;
			}

			ZC_CaptureZone zone = zones[nearest];
			zones.Remove(nearest);

			Faction owner = zone.GetOwningFaction();
			if (!owner)
				neutralZones.Insert(zone);
			else if (owner.GetFactionKey() != m_sSide)
				hostileZones.Insert(zone);
			else if (zone.GetCapturingFaction())
				threatenedZones.Insert(zone);
			else
				ownZones.Insert(zone);
		}
	}

	protected bool IsAttacking(ZC_CaptureZone zone)
	{
		foreach (ZC_OpponentSquad squad : m_aSquads)
		{
			if (squad.IsActive() && squad.m_Zone == zone && !squad.m_bGuard)
				return true;
		}
		return false;
	}

	protected int SendSquads(ZC_CaptureZone zone, int count)
	{
		int sent;
		float strength;
		bool sentWeak;
		while (strength < count && SendNearestSquad(zone, false, sentWeak))
		{
			sent++;
			strength += 1;
			if (sentWeak)
				strength -= 0.5;
		}
		return sent;
	}

	// Squads that lost half their soldiers must not block replacements.
	protected bool IsArmyFull()
	{
		int count;
		foreach (ZC_OpponentSquad squad : m_aSquads)
		{
			if (!squad.IsWeak())
				count++;
		}
		return count >= m_Settings.m_iMaxSquads;
	}

	protected bool SendNearestSquad(ZC_CaptureZone zone, bool guard, out bool weak = false)
	{
		weak = false;
		ZC_OpponentSquad best;
		float bestDistance = float.MAX;
		foreach (ZC_OpponentSquad squad : m_aSquads)
		{
			if (squad.m_bAssigned)
				continue;

			float distance = vector.DistanceXZ(squad.m_Group.GetCenterOfMass(), zone.GetOrigin());
			if (squad.m_Zone == zone)
				distance -= 100000;

			if (distance < bestDistance)
			{
				best = squad;
				bestDistance = distance;
			}
		}

		if (!best)
			return false;

		best.m_bAssigned = true;
		weak = best.IsWeak();
		GiveOrder(best, zone, guard);
		return true;
	}

	protected void GiveOrder(ZC_OpponentSquad squad, ZC_CaptureZone zone, bool guard)
	{
		if (squad.m_Zone == zone && squad.m_bGuard == guard && HasOrder(squad))
			return;

		ClearOrders(squad.m_Group);
		squad.m_Zone = zone;
		squad.m_bGuard = guard;

		ResourceName prefab = ATTACK_WAYPOINT;
		float radius = ATTACK_RADIUS;
		UST_EStance stance = UST_EStance.ASSAULT;
		string order = "attacks";
		if (guard)
		{
			prefab = GUARD_WAYPOINT;
			radius = GUARD_RADIUS;
			stance = UST_EStance.HOLD;
			order = "guards";
		}

		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = zone.GetOrigin();

		squad.m_Waypoint = AIWaypoint.Cast(GetGame().SpawnEntityPrefabLocal(resource, GetGame().GetWorld(), params));
		if (!squad.m_Waypoint)
			return;

		squad.m_Waypoint.SetCompletionRadius(Math.Min(radius, zone.GetSphereRadius()));
		squad.m_Group.UST_SetStance_S(stance);
		squad.m_Group.AddWaypoint(squad.m_Waypoint);
		PrintFormat("[ZC] Opponent %1: a squad of %2 %3 zone %4.", m_sSide, squad.m_Group.GetAgentsCount(), order, zone.GetZoneName());
	}

	protected bool HasOrder(ZC_OpponentSquad squad)
	{
		if (!squad.m_Waypoint)
			return false;

		array<AIWaypoint> waypoints = {};
		squad.m_Group.GetWaypoints(waypoints);
		return waypoints.Contains(squad.m_Waypoint);
	}

	protected void ClearOrders(SCR_AIGroup group)
	{
		array<AIWaypoint> waypoints = {};
		group.GetWaypoints(waypoints);

		foreach (ZC_OpponentSquad squad : m_aSquads)
		{
			if (squad.m_Group == group && squad.m_Waypoint && !waypoints.Contains(squad.m_Waypoint))
				waypoints.Insert(squad.m_Waypoint);
		}

		foreach (AIWaypoint waypoint : waypoints)
		{
			if (!waypoint)
				continue;

			group.RemoveWaypoint(waypoint);
			SCR_EntityHelper.DeleteEntityAndChildren(waypoint);
		}
	}

	protected void TryBuySquad(float time)
	{
		if (m_aPrefabs.IsEmpty() || IsArmyFull())
			return;

		ZC_SideBudgetComponent budget = ZC_SideBudgetComponent.GetForFaction(m_sSide);
		ZC_SpawnBaseComponent base = GetBase();
		if (!budget || !base)
			return;

		if (m_sNextPurchase.IsEmpty())
			m_sNextPurchase = PickPurchase();

		int cost = m_mCosts.Get(m_sNextPurchase);
		if (!budget.CanAfford(cost))
			return;

		AIWorld aiWorld = GetGame().GetAIWorld();
		if (aiWorld && aiWorld.GetLimitOfActiveAIs() > 0 && aiWorld.GetCurrentNumOfActiveAIs() >= aiWorld.GetLimitOfActiveAIs())
			return;

		Resource resource = Resource.Load(m_sNextPurchase);
		if (!resource || !resource.IsValid())
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = GetSpawnPosition(base);

		SCR_AIGroup group = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params));
		if (!group)
			return;

		budget.TrySpend(cost);
		PrintFormat("[ZC] Opponent %1 spent %2 on %3; %4 left.", m_sSide, cost, m_sNextPurchase, budget.GetPoints());

		ZC_OpponentSquad squad = new ZC_OpponentSquad();
		squad.m_Group = group;
		squad.m_fBoughtTime = time;
		m_aSquads.Insert(squad);
		m_sNextPurchase = ResourceName.Empty;
	}

	protected ResourceName PickPurchase()
	{
		int totalWeight;
		foreach (int weight : m_aWeights)
		{
			totalWeight += weight;
		}

		int roll = Math.RandomInt(0, totalWeight);
		foreach (int i, int entryWeight : m_aWeights)
		{
			roll -= entryWeight;
			if (roll < 0)
				return m_aPrefabs[i];
		}
		return m_aPrefabs[0];
	}

	protected vector GetSpawnPosition(ZC_SpawnBaseComponent base)
	{
		vector center = base.GetOwner().GetOrigin();
		float angle = Math.RandomFloat(0, Math.PI2);
		float distance = Math.RandomFloat(0, base.GetRadius() * 0.4);
		vector area = center + Vector(Math.Cos(angle) * distance, 0, Math.Sin(angle) * distance);

		vector position;
		if (SCR_WorldTools.FindEmptyTerrainPosition(position, area, 30, 1.5, 2))
			return position;

		return center;
	}

	protected ZC_SpawnBaseComponent GetBase()
	{
		array<ZC_SpawnBaseComponent> bases = {};
		ZC_SpawnBaseComponent.GetBases(bases);
		foreach (ZC_SpawnBaseComponent base : bases)
		{
			if (base.GetFactionKey() == m_sSide)
				return base;
		}
		return null;
	}

	protected vector GetBasePosition()
	{
		ZC_SpawnBaseComponent base = GetBase();
		if (!base)
			return vector.Zero;

		return base.GetOwner().GetOrigin();
	}
}
