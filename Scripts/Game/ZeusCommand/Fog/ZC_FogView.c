class ZC_FogView
{
	protected ZC_FogComponent m_Fog;
	protected ref array<RplId> m_aSpotted = {};
	protected ref array<ref ZC_FogEntry> m_aEntries = {};
	protected FactionKey m_sSide;
	protected bool m_bRevealAll;
	protected bool m_bWasFogged;

	void ZC_FogView(ZC_FogComponent fog)
	{
		m_Fog = fog;
	}

	void SetSpotted(array<RplId> spotted)
	{
		m_aSpotted.Copy(spotted);
	}

	bool IsRevealAll()
	{
		return m_bRevealAll;
	}

	void SetRevealAll(bool reveal)
	{
		m_bRevealAll = reveal;
	}

	bool IsHidden(SCR_EditableEntityComponent entity)
	{
		if (!IsFogged())
			return false;

		ZC_FogEntry entry = FindEntry(entity);
		return EvaluateHidden(entity, entry && entry.m_bHidden);
	}

	void Refresh(SCR_EditableEntityComponent entity)
	{
		if (!entity)
			return;

		ZC_FogEntry entry = FindEntry(entity);
		if (!entry)
		{
			entry = new ZC_FogEntry(entity);
			m_aEntries.Insert(entry);
		}

		if (!IsFogged())
			return;

		entry.m_bHidden = EvaluateHidden(entity, entry.m_bHidden);
		if (!entry.m_bHidden)
			return;

		UpdateIcon(entity);
		if (IsGameMasterViewOpen())
			entry.HideModel();
	}

	void Update()
	{
		m_sSide = ZC_SideAssignmentComponent.GetPlayerSide(-1);
		bool fogged = IsFogged();
		bool hideModels = fogged && IsGameMasterViewOpen();
		bool refreshAll = fogged != m_bWasFogged;
		m_bWasFogged = fogged;

		array<SCR_EditableEntityComponent> changedGroups = {};
		array<SCR_EditableEntityComponent> changedOthers = {};

		for (int i = m_aEntries.Count() - 1; i >= 0; i--)
		{
			ZC_FogEntry entry = m_aEntries[i];
			SCR_EditableEntityComponent entity = entry.m_Entity;
			if (!entity)
			{
				entry.ShowModel();
				m_aEntries.Remove(i);
				continue;
			}

			bool wasHidden = entry.m_bHidden;
			if (fogged)
				entry.m_bHidden = EvaluateHidden(entity, wasHidden);

			if (hideModels && entry.m_bHidden)
				entry.HideModel();
			else
				entry.ShowModel();

			if (!refreshAll && wasHidden == entry.m_bHidden)
				continue;

			if (entity.GetEntityType() == EEditableEntityType.GROUP)
				changedGroups.Insert(entity);
			else
				changedOthers.Insert(entity);
		}

		// A soldier's icon can only appear after the icon of its group.
		foreach (SCR_EditableEntityComponent entity : changedGroups)
		{
			UpdateIcon(entity);
		}

		foreach (SCR_EditableEntityComponent entity : changedOthers)
		{
			UpdateIcon(entity);
		}
	}

	protected bool IsFogged()
	{
		if (m_bRevealAll || m_sSide.IsEmpty())
			return false;

		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		return match && match.GetState() != ZC_EMatchState.ENDED;
	}

	protected bool IsGameMasterViewOpen()
	{
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		return editorManager && editorManager.IsOpened();
	}

	protected void UpdateIcon(SCR_EditableEntityComponent entity)
	{
		SCR_BaseEditableEntityFilter filter = SCR_BaseEditableEntityFilter.GetInstance(EEditableEntityState.VISIBLE);
		if (filter && entity.IsRegistered())
			filter.Validate(entity);
	}

	protected ZC_FogEntry FindEntry(SCR_EditableEntityComponent entity)
	{
		foreach (ZC_FogEntry entry : m_aEntries)
		{
			if (entry.m_Entity == entity)
				return entry;
		}
		return null;
	}

	protected bool EvaluateHidden(SCR_EditableEntityComponent entity, bool wasHidden)
	{
		if (!entity || !entity.GetOwner())
			return false;

		EEditableEntityType type = entity.GetEntityType();
		bool isUnit = type == EEditableEntityType.CHARACTER || type == EEditableEntityType.VEHICLE;

		// The dead have no side: a body keeps the state it had, and a hidden one shows once a soldier finds it.
		if (isUnit && entity.IsDestroyed())
			return wasHidden && !IsOwnSoldierNear(entity.GetOwner().GetOrigin());

		if (!isUnit && type != EEditableEntityType.GROUP && type != EEditableEntityType.WAYPOINT && !ZC_EditableBaseComponent.Cast(entity))
			return false;

		FactionKey side = ZC_FogComponent.GetSideOf(entity);
		if (side.IsEmpty() || side == m_sSide)
			return false;

		if (type == EEditableEntityType.WAYPOINT)
			return true;

		if (type == EEditableEntityType.GROUP)
			return !HasSpottedMember(entity);

		return !m_aSpotted.Contains(Replication.FindItemId(entity));
	}

	protected bool HasSpottedMember(SCR_EditableEntityComponent group)
	{
		set<SCR_EditableEntityComponent> members = new set<SCR_EditableEntityComponent>();
		group.GetChildren(members, true);
		foreach (SCR_EditableEntityComponent member : members)
		{
			if (member && member.GetEntityType() == EEditableEntityType.CHARACTER && m_aSpotted.Contains(Replication.FindItemId(member)))
				return true;
		}
		return false;
	}

	protected bool IsOwnSoldierNear(vector position)
	{
		float rangeSq = m_Fog.GetCloseRange() * m_Fog.GetCloseRange();
		foreach (ZC_FogEntry entry : m_aEntries)
		{
			SCR_EditableEntityComponent entity = entry.m_Entity;
			if (!entity || entity.GetEntityType() != EEditableEntityType.CHARACTER || !entity.GetOwner())
				continue;

			if (vector.DistanceSq(entity.GetOwner().GetOrigin(), position) <= rangeSq && ZC_FogComponent.GetSideOf(entity) == m_sSide)
				return true;
		}
		return false;
	}
}

class ZC_FogEntry
{
	SCR_EditableEntityComponent m_Entity;
	bool m_bHidden;

	protected ref array<IEntity> m_aHiddenParts = {};

	void ZC_FogEntry(SCR_EditableEntityComponent entity)
	{
		m_Entity = entity;
	}

	void HideModel()
	{
		EEditableEntityType type = m_Entity.GetEntityType();
		if (type == EEditableEntityType.CHARACTER || type == EEditableEntityType.VEHICLE)
			HidePart(m_Entity.GetOwner());
	}

	void ShowModel()
	{
		foreach (IEntity part : m_aHiddenParts)
		{
			if (part && !IsStowed(part))
				part.SetFlags(EntityFlags.VISIBLE, false);
		}
		m_aHiddenParts.Clear();
	}

	protected void HidePart(IEntity part)
	{
		if (!part)
			return;

		if (part.GetFlags() & EntityFlags.VISIBLE)
		{
			part.ClearFlags(EntityFlags.VISIBLE, false);
			if (!m_aHiddenParts.Contains(part))
				m_aHiddenParts.Insert(part);
		}

		IEntity child = part.GetChildren();
		while (child)
		{
			// Soldiers in a vehicle have their own entry.
			if (!ChimeraCharacter.Cast(child))
				HidePart(child);

			child = child.GetSibling();
		}
	}

	// An item put in a pocket or backpack while its owner was hidden must not appear in the open.
	protected bool IsStowed(IEntity part)
	{
		InventoryItemComponent item = InventoryItemComponent.Cast(part.FindComponent(InventoryItemComponent));
		if (!item || !item.GetParentSlot())
			return false;

		return UniversalInventoryStorageComponent.Cast(item.GetParentSlot().GetStorage()) != null;
	}
}
