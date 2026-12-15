[ComponentEditorProps(category: "ZeusCommand", description: "Plays every side that has no player, with the same points, prices and bases as a player.")]
class ZC_OpponentComponentClass : ScriptComponentClass
{
}

class ZC_OpponentComponent : ScriptComponent
{
	[Attribute("2", UIWidgets.ComboBox, "Difficulty selected when the setup phase starts", enums: ParamEnumArray.FromEnum(ZC_EOpponentDifficulty))]
	protected ZC_EOpponentDifficulty m_eDefaultDifficulty;

	[Attribute(desc: "Settings for Easy, Normal and Hard, in that order")]
	protected ref array<ref ZC_OpponentDifficultySettings> m_aDifficulties;

	[Attribute(desc: "Squads the opponent can buy")]
	protected ref array<ref ZC_OpponentSquadEntry> m_aSquads;

	[RplProp()]
	protected ZC_EOpponentDifficulty m_eDifficulty;

	protected ref map<FactionKey, ref ZC_OpponentCommander> m_mCommanders = new map<FactionKey, ref ZC_OpponentCommander>();

	protected static const int TICK_MS = 1000;

	protected static ZC_OpponentComponent s_Instance;

	static ZC_OpponentComponent GetInstance()
	{
		return s_Instance;
	}

	static string GetDifficultyName(ZC_EOpponentDifficulty difficulty)
	{
		switch (difficulty)
		{
			case ZC_EOpponentDifficulty.EASY: return "Easy";
			case ZC_EOpponentDifficulty.NORMAL: return "Normal";
			case ZC_EOpponentDifficulty.HARD: return "Hard";
		}

		return "Off";
	}

	static bool HasFreeSide()
	{
		array<FactionKey> sides = {};
		ZC_SideBudgetComponent.GetSides(sides);
		foreach (FactionKey side : sides)
		{
			if (!ZC_SideAssignmentComponent.HasPlayers(side))
				return true;
		}
		return false;
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode())
			return;

		s_Instance = this;

		if (RplSession.Mode() == RplMode.Client)
			return;

		m_eDifficulty = m_eDefaultDifficulty;
		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
	}

	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(Tick);

		if (s_Instance == this)
			s_Instance = null;

		super.OnDelete(owner);
	}

	ZC_EOpponentDifficulty GetDifficulty()
	{
		return m_eDifficulty;
	}

	void CycleDifficulty_S(int playerId)
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (!match || match.GetState() != ZC_EMatchState.SETUP || !match.IsHost(playerId))
			return;

		if (m_eDifficulty == ZC_EOpponentDifficulty.HARD)
			m_eDifficulty = ZC_EOpponentDifficulty.OFF;
		else
			m_eDifficulty = m_eDifficulty + 1;

		Replication.BumpMe();
	}

	bool PlaceBases_S(out string reason)
	{
		if (!GetSettings())
			return true;

		array<FactionKey> sides = {};
		ZC_SideBudgetComponent.GetSides(sides);
		foreach (FactionKey side : sides)
		{
			if (ZC_SideAssignmentComponent.HasPlayers(side) || ZC_SpawnBaseComponent.HasBase(side))
				continue;

			vector position;
			if (!ZC_OpponentBasePicker.FindPosition(side, position))
			{
				reason = "The opponent found no room for a base. Move your base or the zones further inland";
				return false;
			}

			if (!SpawnBase(side, position))
			{
				reason = "The opponent's base could not be created";
				return false;
			}
		}
		return true;
	}

	protected bool SpawnBase(FactionKey side, vector position)
	{
		Resource resource = Resource.Load(SCR_PlacingEditorComponentClass.ZC_BASE_PREFAB);
		if (!resource || !resource.IsValid())
			return false;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = position;

		IEntity entity = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		if (!entity)
			return false;

		ZC_SpawnBaseComponent base = ZC_SpawnBaseComponent.Cast(entity.FindComponent(ZC_SpawnBaseComponent));
		if (!base)
			return false;

		base.SetSide_S(side);
		return true;
	}

	protected ZC_OpponentDifficultySettings GetSettings()
	{
		int index = m_eDifficulty - 1;
		if (!m_aDifficulties || !m_aDifficulties.IsIndexValid(index))
			return null;

		return m_aDifficulties[index];
	}

	protected void Tick()
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (!match || !match.IsMatchRunning())
			return;

		ZC_OpponentDifficultySettings settings = GetSettings();
		if (!settings)
			return;

		array<FactionKey> sides = {};
		ZC_SideBudgetComponent.GetSides(sides);
		foreach (FactionKey side : sides)
		{
			ZC_OpponentCommander commander = m_mCommanders.Get(side);

			if (ZC_SideAssignmentComponent.HasPlayers(side))
			{
				if (commander)
				{
					commander.Release();
					m_mCommanders.Remove(side);
					PrintFormat("[ZC] Opponent hands %1 over to a player.", side);
				}
				continue;
			}

			if (!commander)
			{
				commander = new ZC_OpponentCommander(side, settings, m_aSquads);
				m_mCommanders.Set(side, commander);
				PrintFormat("[ZC] Opponent (%1) now commands %2.", GetDifficultyName(m_eDifficulty), side);
			}

			commander.Update();
		}
	}
}
