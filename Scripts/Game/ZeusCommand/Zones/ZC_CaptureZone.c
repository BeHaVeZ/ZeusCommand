[EntityEditorProps(category: "ZeusCommand", description: "Zone captured over time by the side with the most units inside. The owner earns victory points.")]
class ZC_CaptureZoneClass : SCR_CaptureAreaClass
{
}

class ZC_CaptureZone : SCR_CaptureArea
{
	[Attribute("A", desc: "Name shown for this zone. Zones added during setup get the next free letter.")]
	protected string m_sAuthoredName;

	[RplProp(onRplName: "OnZoneNameReplicated")]
	protected string m_sZoneName;

	[Attribute("30", UIWidgets.EditBox, "Seconds a side needs the majority in the zone to capture it", params: "1 inf")]
	protected float m_fCaptureTime;

	[Attribute("1", UIWidgets.EditBox, "Victory points the owner earns per tick", params: "0 inf")]
	protected int m_iVictoryPointsPerTick;

	[Attribute("1", UIWidgets.EditBox, "Seconds between victory point ticks", params: "0.1 inf")]
	protected float m_fScoreTickInterval;

	[Attribute("1", desc: "Draw the zone and its state (Workbench / diag builds only)")]
	protected bool m_bShowDebug;

	[RplProp()]
	protected int m_iCapturingFactionIndex = -1;

	[RplProp()]
	protected int m_iCaptureProgressPercent;

	protected float m_fCaptureProgress;
	protected float m_fScoreTimer;
	protected SCR_MapDescriptorComponent m_MapDescriptor;
	protected vector m_vMapPosition;

	protected static const int DEBUG_CIRCLE_SEGMENTS = 48;

	protected static ref array<ZC_CaptureZone> s_aZones = {};

	protected override void OnInit(IEntity owner)
	{
		super.OnInit(owner);

		if (!GetGame().InPlayMode())
			return;

		if (m_sZoneName.IsEmpty())
			m_sZoneName = m_sAuthoredName;

		if (m_pRplComponent && m_pRplComponent.IsMaster() && FindZoneByName(m_sZoneName))
			m_sZoneName = GetFreeZoneName();

		s_aZones.Insert(this);

		m_MapDescriptor = SCR_MapDescriptorComponent.Cast(FindComponent(SCR_MapDescriptorComponent));
		InitMapDescriptor();

#ifdef ENABLE_DIAG
		if (m_bShowDebug)
			GetGame().GetCallqueue().CallLater(DrawDebug, 0, true);
#endif
	}

	void ~ZC_CaptureZone()
	{
		if (s_aZones)
			s_aZones.RemoveItem(this);

		if (GetGame())
			GetGame().GetCallqueue().Remove(DrawDebug);
	}

	static void GetZones(notnull array<ZC_CaptureZone> outZones)
	{
		outZones.Copy(s_aZones);
	}

	string GetZoneName()
	{
		return m_sZoneName;
	}

	protected static ZC_CaptureZone FindZoneByName(string zoneName)
	{
		foreach (ZC_CaptureZone zone : s_aZones)
		{
			if (zone.GetZoneName() == zoneName)
				return zone;
		}
		return null;
	}

	protected static string GetFreeZoneName()
	{
		string letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
		for (int i = 0; i < letters.Length(); i++)
		{
			string zoneName = letters.Substring(i, 1);
			if (!FindZoneByName(zoneName))
				return zoneName;
		}
		return (s_aZones.Count() + 1).ToString();
	}

	protected void OnZoneNameReplicated()
	{
		if (!m_MapDescriptor)
			return;

		MapItem item = m_MapDescriptor.Item();
		if (item)
			item.SetDisplayName(m_sZoneName);
	}

	Faction GetCapturingFaction()
	{
		if (m_iCapturingFactionIndex < 0)
			return null;

		return GetGame().GetFactionManager().GetFactionByIndex(m_iCapturingFactionIndex);
	}

	int GetCaptureProgressPercent()
	{
		return m_iCaptureProgressPercent;
	}

	protected override Faction EvaluateOwnerFaction()
	{
		return m_pOwnerFaction;
	}

	protected override void OnFrame(IEntity owner, float timeSlice)
	{
		super.OnFrame(owner, timeSlice);

		UpdateMapPosition();

		if (!m_pRplComponent || !m_pRplComponent.IsMaster())
			return;

		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (match && !match.IsMatchRunning())
			return;

		UpdateCapture(timeSlice);
		UpdateScore(timeSlice, match);
	}

	protected void UpdateCapture(float timeSlice)
	{
		Faction leader = GetMajorityFaction();
		if (!leader)
			return;

		Faction capturing = GetCapturingFaction();
		float step = timeSlice / m_fCaptureTime;

		if (leader == m_pOwnerFaction)
		{
			SetCaptureProgress(capturing, m_fCaptureProgress - step);
			return;
		}

		if (leader != capturing)
		{
			SetCaptureProgress(leader, step);
			return;
		}

		if (m_fCaptureProgress + step < 1)
		{
			SetCaptureProgress(leader, m_fCaptureProgress + step);
			return;
		}

		Faction previousOwner = m_pOwnerFaction;
		SetOwningFactionInternal(previousOwner, leader);
		SetOwningFactionInternalAuthority(previousOwner, leader);
		SetCaptureProgress(null, 0);
		PrintFormat("[ZC] Zone %1 captured by %2.", m_sZoneName, leader.GetFactionKey());
	}

	protected void UpdateScore(float timeSlice, ZC_MatchComponent match)
	{
		if (!match || !m_pOwnerFaction || GetCapturingFaction())
		{
			m_fScoreTimer = 0;
			return;
		}

		m_fScoreTimer += timeSlice;
		while (m_fScoreTimer >= m_fScoreTickInterval)
		{
			m_fScoreTimer -= m_fScoreTickInterval;
			match.AwardVictoryPoints(m_pOwnerFaction.GetFactionKey(), m_iVictoryPointsPerTick);
		}
	}

	protected Faction GetMajorityFaction()
	{
		Faction leader;
		int leaderCount;
		bool tied;

		foreach (Faction faction, array<SCR_ChimeraCharacter> occupants : m_mOccupants)
		{
			int count = occupants.Count();
			if (count > leaderCount)
			{
				leader = faction;
				leaderCount = count;
				tied = false;
			}
			else if (count > 0 && count == leaderCount)
			{
				tied = true;
			}
		}

		if (tied)
			return null;

		return leader;
	}

	protected void SetCaptureProgress(Faction capturing, float progress)
	{
		m_fCaptureProgress = Math.Clamp(progress, 0, 1);
		if (m_fCaptureProgress <= 0)
			capturing = null;

		int factionIndex = -1;
		if (capturing)
			factionIndex = GetGame().GetFactionManager().GetFactionIndex(capturing);

		int percent = m_fCaptureProgress * 100;
		if (factionIndex == m_iCapturingFactionIndex && percent == m_iCaptureProgressPercent)
			return;

		m_iCapturingFactionIndex = factionIndex;
		m_iCaptureProgressPercent = percent;
		Replication.BumpMe();
	}

	protected override void OnOwningFactionChanged(Faction previousFaction, Faction newFaction)
	{
		super.OnOwningFactionChanged(previousFaction, newFaction);
		UpdateMapDescriptor();
	}

	protected void UpdateMapPosition()
	{
		vector origin = GetOrigin();
		if (!m_MapDescriptor || vector.DistanceSqXZ(origin, m_vMapPosition) < 1)
			return;

		m_vMapPosition = origin;
		MapItem item = m_MapDescriptor.Item();
		if (item)
			item.SetPos(origin[0], origin[2]);
	}

	protected void InitMapDescriptor()
	{
		if (!m_MapDescriptor)
			return;

		MapItem item = m_MapDescriptor.Item();
		if (!item)
			return;

		MapDescriptorProps props = item.GetProps();
		if (!props)
			return;

		props.SetIconSize(0.65, 0.65, 0.65);
		props.SetTextSize(32, 32, 32);
		props.SetTextBold();
		props.SetTextOffsetX(-10);
		props.SetTextOffsetY(-16.5);
		props.Activate(true);
		item.SetProps(props);
		item.SetDisplayName(m_sZoneName);

		m_vMapPosition = GetOrigin();
		item.SetPos(m_vMapPosition[0], m_vMapPosition[2]);
		item.SetVisible(true);

		UpdateMapDescriptor();
	}

	protected void UpdateMapDescriptor()
	{
		if (!m_MapDescriptor)
			return;

		MapItem item = m_MapDescriptor.Item();
		if (!item)
			return;

		MapDescriptorProps props = item.GetProps();
		if (!props)
			return;

		Color color = Color.White;
		if (m_pOwnerFaction)
			color = m_pOwnerFaction.GetFactionColor();

		props.SetFrontColor(color);
		props.SetTextColor(color);
		props.Activate(true);
		item.SetProps(props);
	}

	protected void DrawDebug()
	{
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (!editorManager || !editorManager.IsOpened())
			return;

		DrawDebugCircle();

		if (s_aZones.IsEmpty() || s_aZones[0] != this)
			return;

		DbgUI.Begin("ZC Zones");
		foreach (ZC_CaptureZone zone : s_aZones)
		{
			DbgUI.Text(zone.GetDebugLine());
		}
		DbgUI.End();
	}

	protected string GetDebugLine()
	{
		string line = m_sZoneName + ": ";
		if (m_pOwnerFaction)
			line += m_pOwnerFaction.GetFactionKey();
		else
			line += "neutral";

		Faction capturing = GetCapturingFaction();
		if (capturing)
			line += " | " + capturing.GetFactionKey() + " capturing " + m_iCaptureProgressPercent + "%";

		foreach (Faction faction, array<SCR_ChimeraCharacter> occupants : m_mOccupants)
		{
			if (!occupants.IsEmpty())
				line += " | " + faction.GetFactionKey() + " " + occupants.Count();
		}

		return line;
	}

	protected void DrawDebugCircle()
	{
		int color = ARGB(255, 255, 255, 255);
		if (m_pOwnerFaction)
			color = m_pOwnerFaction.GetFactionColor().PackToInt();

		BaseWorld world = GetWorld();
		vector center = GetOrigin();
		float radius = GetSphereRadius();
		vector points[DEBUG_CIRCLE_SEGMENTS + 1];

		for (int i = 0; i <= DEBUG_CIRCLE_SEGMENTS; i++)
		{
			float angle = Math.PI2 * i / DEBUG_CIRCLE_SEGMENTS;
			float x = center[0] + Math.Cos(angle) * radius;
			float z = center[2] + Math.Sin(angle) * radius;
			points[i] = Vector(x, world.GetSurfaceY(x, z) + 1, z);
		}

		Shape.CreateLines(color, ShapeFlags.ONCE | ShapeFlags.NOZBUFFER, points, DEBUG_CIRCLE_SEGMENTS + 1);
	}
}
