modded class SCR_PlayerController
{
	void ZC_RequestReady(bool ready)
	{
		Rpc(RpcAsk_ZC_SetReady, ready);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ZC_SetReady(bool ready)
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (match)
			match.SetPlayerReady(GetPlayerId(), ready);
	}

	void ZC_RequestNextDifficulty()
	{
		Rpc(RpcAsk_ZC_NextDifficulty);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ZC_NextDifficulty()
	{
		ZC_OpponentComponent opponent = ZC_OpponentComponent.GetInstance();
		if (opponent)
			opponent.CycleDifficulty_S(GetPlayerId());
	}

	void ZC_SendSpotted(array<RplId> spotted)
	{
		Rpc(RpcDo_ZC_Spotted, spotted);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ZC_Spotted(array<RplId> spotted)
	{
		ZC_FogComponent fog = ZC_FogComponent.GetInstance();
		if (fog && fog.GetView())
			fog.GetView().SetSpotted(spotted);
	}

	void ZC_SendMessage(string message)
	{
		Rpc(RpcDo_ZC_Message, message);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ZC_Message(string message)
	{
		ZC_PlayerMessages.SetLocalMessage(message);
	}
}

class ZC_PlayerMessages
{
	protected static string s_sMessage;
	protected static int s_iMessageTime;

	static void Notify(int playerId, string message)
	{
		if (RplSession.Mode() == RplMode.Client)
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (controller)
			controller.ZC_SendMessage(message);
	}

	static void SetLocalMessage(string message)
	{
		s_sMessage = message;
		s_iMessageTime = System.GetTickCount();
	}

	static string GetRecentMessage(int maxAgeMs)
	{
		if (s_sMessage.IsEmpty() || System.GetTickCount() - s_iMessageTime > maxAgeMs)
			return string.Empty;

		return s_sMessage;
	}

	static void RequestReady(bool ready)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.ZC_RequestReady(ready);
	}
}
