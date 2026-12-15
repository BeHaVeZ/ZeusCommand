modded class SCR_PlacingEditorComponentClass
{
	static const ResourceName ZC_BASE_PREFAB = "{6166DD1A1D3AE6F0}Prefabs/ZeusCommand/ZC_SpawnBase.et";
	static const ResourceName ZC_ZONE_PREFAB = "{3C5EE57F83C0E07D}Prefabs/ZeusCommand/ZC_CaptureZone.et";
	protected static const int ZC_SETUP_PREFAB_COUNT = 2;

	protected ResourceName ZC_GetSetupPrefab(int setupIndex)
	{
		if (setupIndex == 0)
			return ZC_BASE_PREFAB;

		if (setupIndex == 1)
			return ZC_ZONE_PREFAB;

		return ResourceName.Empty;
	}

	protected int ZC_GetSetupIndex(ResourceName prefab)
	{
		if (prefab == ZC_BASE_PREFAB)
			return 0;

		if (prefab == ZC_ZONE_PREFAB)
			return 1;

		return -1;
	}

	override ResourceName GetPrefab(int index)
	{
		int setupIndex = index - m_iPrefabCount;
		if (setupIndex >= 0 && setupIndex < ZC_SETUP_PREFAB_COUNT)
			return ZC_GetSetupPrefab(setupIndex);

		return super.GetPrefab(index);
	}

	override int GetPrefabID(ResourceName prefab)
	{
		int setupIndex = ZC_GetSetupIndex(prefab);
		if (setupIndex >= 0)
			return m_iPrefabCount + setupIndex;

		return super.GetPrefabID(prefab);
	}

	override int CountPrefabs()
	{
		return m_iPrefabCount + ZC_SETUP_PREFAB_COUNT;
	}

	override int GetPrefabs(out notnull array<ResourceName> outPrefabs, bool onlyExposed = false)
	{
		super.GetPrefabs(outPrefabs, onlyExposed);

		// The content browser uses list positions as prefab IDs, so hidden registries are padded to keep these IDs.
		while (outPrefabs.Count() < m_iPrefabCount)
		{
			outPrefabs.Insert(ResourceName.Empty);
		}

		for (int i = 0; i < ZC_SETUP_PREFAB_COUNT; i++)
		{
			outPrefabs.Insert(ZC_GetSetupPrefab(i));
		}

		return outPrefabs.Count();
	}
}
