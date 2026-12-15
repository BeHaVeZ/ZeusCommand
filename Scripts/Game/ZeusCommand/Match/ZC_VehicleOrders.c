modded class SCR_AIVehicleCombatActivity
{
	protected AIWaypoint m_ZC_LoggedWaypoint;

	// The base game parks a vehicle as soon as its crew sees an enemy nearby, which drops the player's move order.
	override float CustomEvaluate()
	{
		float priority = super.CustomEvaluate();
		if (priority <= 0 || !ZC_MatchComponent.GetInstance() || !ZC_HasMoveOrder())
			return priority;

		AIWaypoint waypoint = m_Utility.m_Owner.GetCurrentWaypoint();
		if (m_ZC_LoggedWaypoint != waypoint)
		{
			m_ZC_LoggedWaypoint = waypoint;
			Print("[ZC] A vehicle crew met enemies and keeps following its move order.", LogLevel.NORMAL);
		}

		return 0;
	}

	protected bool ZC_HasMoveOrder()
	{
		AIWaypoint waypoint = m_Utility.m_Owner.GetCurrentWaypoint();
		if (!waypoint || SCR_SearchAndDestroyWaypoint.Cast(waypoint) || SCR_DefendWaypoint.Cast(waypoint))
			return false;

		SCR_AIMoveActivity move = SCR_AIMoveActivity.Cast(m_Utility.FindActionOfType(SCR_AIMoveActivity));
		if (!move || move.m_RelatedWaypoint != waypoint)
			return false;

		EAIActionState state = move.GetActionState();
		return state != EAIActionState.COMPLETED && state != EAIActionState.FAILED;
	}
}
