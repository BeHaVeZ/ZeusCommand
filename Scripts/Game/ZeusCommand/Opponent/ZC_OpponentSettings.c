enum ZC_EOpponentDifficulty
{
	OFF,
	EASY,
	NORMAL,
	HARD
}

[BaseContainerProps()]
class ZC_OpponentDifficultySettings
{
	[Attribute("15", UIWidgets.EditBox, "Seconds between two decisions", params: "1 inf")]
	float m_fThinkInterval;

	[Attribute("6", UIWidgets.EditBox, "Maximum number of squads alive at once", params: "1 inf")]
	int m_iMaxSquads;

	[Attribute("2", UIWidgets.EditBox, "Squads sent together to attack or retake a zone", params: "1 inf")]
	int m_iSquadsPerAttack;

	[Attribute("1", UIWidgets.EditBox, "Zones attacked at the same time", params: "1 inf")]
	int m_iFronts;

	[Attribute("50", UIWidgets.ComboBox, "Combat skill of the soldiers", enums: ParamEnumArray.FromEnum(EAISkill))]
	EAISkill m_eSkill;
}

[BaseContainerProps()]
class ZC_OpponentSquadEntry
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Group prefab. Its faction decides which side can buy it", params: "et")]
	ResourceName m_sPrefab;

	[Attribute("1", UIWidgets.EditBox, "How often this squad is chosen compared to the others", params: "0 inf")]
	int m_iWeight;
}
