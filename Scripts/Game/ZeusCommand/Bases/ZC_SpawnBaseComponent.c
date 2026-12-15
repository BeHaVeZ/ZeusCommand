[ComponentEditorProps(category: "ZeusCommand", description: "Area in which a side can place and move its units.")]
class ZC_SpawnBaseComponentClass : ScriptComponentClass
{
}

class ZC_SpawnBaseComponent : ScriptComponent
{
	[Attribute("150", UIWidgets.EditBox, "Radius in meters in which the side can place units", params: "1 inf")]
	protected float m_fRadius;

	[Attribute("1", desc: "Draw the base radius on the ground (Workbench / diag builds only)")]
	protected bool m_bShowDebug;

	protected static const int DEBUG_CIRCLE_SEGMENTS = 48;

	protected static ref array<ZC_SpawnBaseComponent> s_aBases = {};

	protected SCR_FactionAffiliationComponent m_Affiliation;

	static void GetBases(notnull array<ZC_SpawnBaseComponent> outBases)
	{
		outBases.Copy(s_aBases);
	}

	static bool HasBase(FactionKey factionKey)
	{
		foreach (ZC_SpawnBaseComponent base : s_aBases)
		{
			if (base.GetFactionKey() == factionKey)
				return true;
		}
		return false;
	}

	static bool IsInBaseOf(FactionKey factionKey, vector position)
	{
		foreach (ZC_SpawnBaseComponent base : s_aBases)
		{
			if (base.GetFactionKey() == factionKey && base.Contains(position))
				return true;
		}
		return false;
	}

	static bool CanUseLocation(FactionKey factionKey, vector position)
	{
		if (!HasBase(factionKey))
			return !ZC_MatchComponent.GetInstance();

		return IsInBaseOf(factionKey, position);
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode())
			return;

		s_aBases.Insert(this);
		m_Affiliation = SCR_FactionAffiliationComponent.Cast(owner.FindComponent(SCR_FactionAffiliationComponent));

#ifdef ENABLE_DIAG
		if (m_bShowDebug)
			GetGame().GetCallqueue().CallLater(DrawDebug, 0, true);
#endif
	}

	void SetSide_S(FactionKey factionKey)
	{
		if (m_Affiliation)
			m_Affiliation.SetAffiliatedFactionByKey(factionKey);

		PrintFormat("[ZC] %1 placed its base at %2.", factionKey, GetOwner().GetOrigin());
	}

	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(DrawDebug);
		s_aBases.RemoveItem(this);

		super.OnDelete(owner);
	}

	FactionKey GetFactionKey()
	{
		if (!m_Affiliation)
			return string.Empty;

		Faction faction = m_Affiliation.GetAffiliatedFaction();
		if (!faction)
			return string.Empty;

		return faction.GetFactionKey();
	}

	float GetRadius()
	{
		return m_fRadius;
	}

	bool Contains(vector position)
	{
		return vector.DistanceSqXZ(GetOwner().GetOrigin(), position) <= m_fRadius * m_fRadius;
	}

	protected void DrawDebug()
	{
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (!editorManager || !editorManager.IsOpened())
			return;

		if (ZC_FogComponent.IsHidden(SCR_EditableEntityComponent.GetEditableEntity(GetOwner())))
			return;

		BaseWorld world = GetGame().GetWorld();
		vector center = GetOwner().GetOrigin();
		vector points[DEBUG_CIRCLE_SEGMENTS + 1];

		for (int i = 0; i <= DEBUG_CIRCLE_SEGMENTS; i++)
		{
			float angle = Math.PI2 * i / DEBUG_CIRCLE_SEGMENTS;
			float x = center[0] + Math.Cos(angle) * m_fRadius;
			float z = center[2] + Math.Sin(angle) * m_fRadius;
			points[i] = Vector(x, world.GetSurfaceY(x, z) + 1, z);
		}

		Shape.CreateLines(ARGB(255, 255, 200, 0), ShapeFlags.ONCE | ShapeFlags.NOZBUFFER, points, DEBUG_CIRCLE_SEGMENTS + 1);
	}
}
