[ComponentEditorProps(category: "ZeusCommand", description: "Fog of war: players only see enemies that their own side has spotted.")]
class ZC_FogComponentClass : ScriptComponentClass
{
}

class ZC_FogSide
{
	ref map<RplId, float> m_mLastSeen = new map<RplId, float>();
	ref array<RplId> m_aFoundBases = {};
	ref array<RplId> m_aSpotted = {};
	int m_iVersion;
	bool m_bContact;
}

class ZC_FogUnit
{
	SCR_EditableEntityComponent m_Entity;
	SCR_EditableEntityComponent m_Vehicle;
	FactionKey m_sSide;
	vector m_vPosition;
}

class ZC_FogComponent : ScriptComponent
{
	[Attribute("1", desc: "Hide enemies that the player's side can't see")]
	protected bool m_bEnabled;

	[Attribute("5", UIWidgets.EditBox, "Seconds an enemy stays visible after losing sight of it", params: "0 inf")]
	protected float m_fHoldTime;

	[Attribute("30", UIWidgets.EditBox, "Enemies within this distance in meters of a soldier are always spotted", params: "0 inf")]
	protected float m_fCloseRange;

	[Attribute("300", UIWidgets.EditBox, "Distance in meters at which a soldier finds the enemy base", params: "0 inf")]
	protected float m_fBaseRange;

	[Attribute("500", UIWidgets.EditBox, "Milliseconds between spotting updates on the server", params: "100 inf")]
	protected int m_iServerInterval;

	[Attribute("250", UIWidgets.EditBox, "Milliseconds between visibility updates on the player's screen", params: "50 inf")]
	protected int m_iViewInterval;

	protected ref array<SCR_EditableEntityComponent> m_aTracked = {};
	protected ref map<FactionKey, ref ZC_FogSide> m_mSides = new map<FactionKey, ref ZC_FogSide>();
	protected ref map<int, string> m_mSentVersions = new map<int, string>();
	protected ref array<BaseTarget> m_aTargets = {};
	protected ref ZC_FogView m_View;

	protected static ZC_FogComponent s_Instance;

	static ZC_FogComponent GetInstance()
	{
		return s_Instance;
	}

	static bool IsHidden(SCR_EditableEntityComponent entity)
	{
		return s_Instance && s_Instance.m_View && s_Instance.m_View.IsHidden(entity);
	}

	static FactionKey GetSideOf(SCR_EditableEntityComponent entity)
	{
		if (!entity || !entity.GetOwner())
			return string.Empty;

		Faction faction;
		switch (entity.GetEntityType())
		{
			case EEditableEntityType.WAYPOINT:
				return GetSideOf(entity.GetAIGroup());

			case EEditableEntityType.GROUP:
			{
				SCR_AIGroup group = SCR_AIGroup.Cast(entity.GetOwner());
				if (group)
					faction = group.GetFaction();
				break;
			}

			default:
				faction = entity.GetFaction();
		}

		if (!faction || !ZC_SideBudgetComponent.GetForFaction(faction.GetFactionKey()))
			return string.Empty;

		return faction.GetFactionKey();
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode() || !m_bEnabled)
			return;

		s_Instance = this;

		if (!System.IsConsoleApp())
			m_View = new ZC_FogView(this);

		GetGame().GetCallqueue().CallLater(StartTracking, 0);
	}

	override void OnDelete(IEntity owner)
	{
		if (s_Instance == this)
			s_Instance = null;

		ScriptCallQueue queue = GetGame().GetCallqueue();
		queue.Remove(StartTracking);
		queue.Remove(UpdateServer);
		queue.Remove(UpdateView);

		SCR_EditableEntityCore core = GetEntityCore();
		if (core)
			core.Event_OnEntityRegistered.Remove(Track);

		super.OnDelete(owner);
	}

	protected SCR_EditableEntityCore GetEntityCore()
	{
		return SCR_EditableEntityCore.Cast(SCR_EditableEntityCore.GetInstance(SCR_EditableEntityCore));
	}

	protected void StartTracking()
	{
		SCR_EditableEntityCore core = GetEntityCore();
		if (!core)
		{
			Print("[ZC] No editable entity core; fog of war is off.", LogLevel.WARNING);
			return;
		}

		set<SCR_EditableEntityComponent> entities = new set<SCR_EditableEntityComponent>();
		core.GetAllEntities(entities);
		foreach (SCR_EditableEntityComponent entity : entities)
		{
			Track(entity);
		}
		core.Event_OnEntityRegistered.Insert(Track);

		if (RplSession.Mode() != RplMode.Client)
			GetGame().GetCallqueue().CallLater(UpdateServer, m_iServerInterval, true);

		if (m_View)
			GetGame().GetCallqueue().CallLater(UpdateView, m_iViewInterval, true);
	}

	protected void Track(SCR_EditableEntityComponent entity)
	{
		if (!entity || m_aTracked.Contains(entity))
			return;

		EEditableEntityType type = entity.GetEntityType();
		bool isUnit = type == EEditableEntityType.CHARACTER || type == EEditableEntityType.VEHICLE || type == EEditableEntityType.GROUP || type == EEditableEntityType.WAYPOINT;
		if (!isUnit && !ZC_EditableBaseComponent.Cast(entity))
			return;

		m_aTracked.Insert(entity);

		if (m_View)
			GetGame().GetCallqueue().CallLater(m_View.Refresh, 0, false, entity);
	}

	array<SCR_EditableEntityComponent> GetTracked()
	{
		return m_aTracked;
	}

	float GetCloseRange()
	{
		return m_fCloseRange;
	}

	ZC_FogView GetView()
	{
		return m_View;
	}

	protected void UpdateView()
	{
		m_View.Update();
	}

	protected void UpdateServer()
	{
		for (int i = m_aTracked.Count() - 1; i >= 0; i--)
		{
			if (!m_aTracked[i])
				m_aTracked.Remove(i);
		}

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);

		array<FactionKey> sides = {};
		foreach (int playerId : players)
		{
			FactionKey side = ZC_SideAssignmentComponent.GetPlayerSide(playerId);
			if (!side.IsEmpty() && !sides.Contains(side))
				sides.Insert(side);
		}

		if (sides.IsEmpty())
			return;

		array<ref ZC_FogUnit> soldiers = {};
		array<ref ZC_FogUnit> vehicles = {};
		array<ref ZC_FogUnit> bases = {};
		CollectUnits(soldiers, vehicles, bases);

		foreach (FactionKey side : sides)
		{
			UpdateSide(side, soldiers, vehicles, bases);
		}

		foreach (int playerId : players)
		{
			SendToPlayer(playerId);
		}
	}

	protected void CollectUnits(array<ref ZC_FogUnit> soldiers, array<ref ZC_FogUnit> vehicles, array<ref ZC_FogUnit> bases)
	{
		foreach (SCR_EditableEntityComponent entity : m_aTracked)
		{
			EEditableEntityType type = entity.GetEntityType();
			if (type == EEditableEntityType.GROUP || type == EEditableEntityType.WAYPOINT || entity.IsDestroyed())
				continue;

			FactionKey side = GetSideOf(entity);
			if (side.IsEmpty())
				continue;

			ZC_FogUnit unit = new ZC_FogUnit();
			unit.m_Entity = entity;
			unit.m_sSide = side;
			unit.m_vPosition = entity.GetOwner().GetOrigin();

			if (type == EEditableEntityType.CHARACTER)
			{
				unit.m_Vehicle = entity.GetVehicle();
				soldiers.Insert(unit);
			}
			else if (type == EEditableEntityType.VEHICLE)
			{
				vehicles.Insert(unit);
			}
			else
			{
				bases.Insert(unit);
			}
		}
	}

	protected void UpdateSide(FactionKey side, array<ref ZC_FogUnit> soldiers, array<ref ZC_FogUnit> vehicles, array<ref ZC_FogUnit> bases)
	{
		ZC_FogSide data = m_mSides.Get(side);
		if (!data)
		{
			data = new ZC_FogSide();
			m_mSides.Set(side, data);
		}

		float now = GetGame().GetWorld().GetWorldTime();

		array<ZC_FogUnit> observers = {};
		foreach (ZC_FogUnit soldier : soldiers)
		{
			if (soldier.m_sSide != side)
				continue;

			observers.Insert(soldier);
			AddSightings(side, data, soldier, now);
		}

		array<ZC_CaptureZone> zones = {};
		ZC_CaptureZone.GetZones(zones);
		for (int i = zones.Count() - 1; i >= 0; i--)
		{
			Faction zoneOwner = zones[i].GetOwningFaction();
			if (!zoneOwner || zoneOwner.GetFactionKey() != side)
				zones.Remove(i);
		}

		foreach (ZC_FogUnit soldier : soldiers)
		{
			if (soldier.m_sSide != side && IsInOwnArea(side, soldier.m_vPosition, observers, zones))
				Spot(data, soldier.m_Entity, now);
		}

		foreach (ZC_FogUnit vehicle : vehicles)
		{
			if (vehicle.m_sSide != side && IsInOwnArea(side, vehicle.m_vPosition, observers, zones))
				Spot(data, vehicle.m_Entity, now);
		}

		ShareWithCrew(side, data, soldiers);

		foreach (ZC_FogUnit base : bases)
		{
			if (base.m_sSide == side)
				continue;

			RplId baseId = Replication.FindItemId(base.m_Entity);
			if (!data.m_aFoundBases.Contains(baseId) && IsAnyWithin(observers, base.m_vPosition, m_fBaseRange))
			{
				data.m_aFoundBases.Insert(baseId);
				PrintFormat("[ZC] Fog: %1 found the base of %2.", side, base.m_sSide);
			}
		}

		Publish(side, data, now);
	}

	protected void AddSightings(FactionKey side, ZC_FogSide data, ZC_FogUnit soldier, float now)
	{
		PerceptionComponent perception = PerceptionComponent.Cast(soldier.m_Entity.GetOwner().FindComponent(PerceptionComponent));
		if (!perception)
			return;

		m_aTargets.Clear();
		perception.GetTargetsList(m_aTargets, ETargetCategory.ENEMY);
		foreach (BaseTarget target : m_aTargets)
		{
			if (!target)
				continue;

			float timeSinceSeen = target.GetTimeSinceSeen();
			IEntity targetEntity = target.GetTargetEntity();
			if (timeSinceSeen > m_fHoldTime || !targetEntity)
				continue;

			SCR_EditableEntityComponent entity = SCR_EditableEntityComponent.GetEditableEntity(targetEntity);
			if (!entity)
				entity = SCR_EditableEntityComponent.GetEditableEntity(targetEntity.GetRootParent());

			if (entity && GetSideOf(entity) != side)
				Spot(data, entity, now - timeSinceSeen * 1000);
		}
	}

	protected bool IsInOwnArea(FactionKey side, vector position, array<ZC_FogUnit> observers, array<ZC_CaptureZone> ownZones)
	{
		if (ZC_SpawnBaseComponent.IsInBaseOf(side, position))
			return true;

		foreach (ZC_CaptureZone zone : ownZones)
		{
			if (vector.DistanceXZ(zone.GetOrigin(), position) <= zone.GetSphereRadius())
				return true;
		}

		return IsAnyWithin(observers, position, m_fCloseRange);
	}

	protected bool IsAnyWithin(array<ZC_FogUnit> units, vector position, float range)
	{
		float rangeSq = range * range;
		foreach (ZC_FogUnit unit : units)
		{
			if (vector.DistanceSq(unit.m_vPosition, position) <= rangeSq)
				return true;
		}
		return false;
	}

	protected void Spot(ZC_FogSide data, SCR_EditableEntityComponent entity, float time)
	{
		RplId id = Replication.FindItemId(entity);
		if (!id.IsValid())
			return;

		float previous;
		if (!data.m_mLastSeen.Find(id, previous) || previous < time)
			data.m_mLastSeen.Set(id, time);
	}

	protected void ShareWithCrew(FactionKey side, ZC_FogSide data, array<ref ZC_FogUnit> soldiers)
	{
		foreach (ZC_FogUnit soldier : soldiers)
		{
			float time;
			if (soldier.m_sSide != side && soldier.m_Vehicle && data.m_mLastSeen.Find(Replication.FindItemId(soldier.m_Entity), time))
				Spot(data, soldier.m_Vehicle, time);
		}

		foreach (ZC_FogUnit soldier : soldiers)
		{
			float time;
			if (soldier.m_sSide != side && soldier.m_Vehicle && data.m_mLastSeen.Find(Replication.FindItemId(soldier.m_Vehicle), time))
				Spot(data, soldier.m_Entity, time);
		}
	}

	protected void Publish(FactionKey side, ZC_FogSide data, float now)
	{
		array<RplId> spotted = {};
		array<RplId> expired = {};
		foreach (RplId id, float time : data.m_mLastSeen)
		{
			if (now - time > m_fHoldTime * 1000)
				expired.Insert(id);
			else
				spotted.Insert(id);
		}

		foreach (RplId id : expired)
		{
			data.m_mLastSeen.Remove(id);
		}

		bool contact = !spotted.IsEmpty();
		if (contact != data.m_bContact)
		{
			data.m_bContact = contact;
			if (contact)
				PrintFormat("[ZC] Fog: %1 spots enemies.", side);
			else
				PrintFormat("[ZC] Fog: %1 lost sight of all enemies.", side);
		}

		foreach (RplId id : data.m_aFoundBases)
		{
			spotted.Insert(id);
		}

		bool changed = spotted.Count() != data.m_aSpotted.Count();
		for (int i = 0; !changed && i < spotted.Count(); i++)
		{
			changed = !data.m_aSpotted.Contains(spotted[i]);
		}

		if (!changed)
			return;

		data.m_aSpotted = spotted;
		data.m_iVersion++;
	}

	protected void SendToPlayer(int playerId)
	{
		FactionKey side = ZC_SideAssignmentComponent.GetPlayerSide(playerId);
		ZC_FogSide data = m_mSides.Get(side);
		if (!data)
			return;

		string version = string.Format("%1|%2", side, data.m_iVersion);
		if (m_mSentVersions.Get(playerId) == version)
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller)
			return;

		controller.ZC_SendSpotted(data.m_aSpotted);
		m_mSentVersions.Set(playerId, version);
	}
}
