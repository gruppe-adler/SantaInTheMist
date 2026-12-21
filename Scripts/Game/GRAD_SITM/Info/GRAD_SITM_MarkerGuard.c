//------------------------------------------------------------------------------------------------
//! A marker without a widget made the game's marker update throw on nearly every frame of the
//! spectator map (client log of 21 Dec, 'SCR_MapMarkerBase.OnUpdate', m_wRoot). Such markers are
//! set aside while the game updates the others; the map creates their widgets when it next opens.
//!
//! The manager is modded, not the marker: a modded SCR_MapMarkerBase does not compile (its
//! replication methods would have to be declared again).
modded class SCR_MapMarkerManagerComponent
{
	override void Update(float timeSlice)
	{
		array<ref SCR_MapMarkerBase> heldBack = {};
		for (int i = m_aStaticMarkers.Count() - 1; i >= 0; i--)
		{
			if (m_aStaticMarkers[i].GetRootWidget())
				continue;

			heldBack.Insert(m_aStaticMarkers[i]);
			m_aStaticMarkers.RemoveOrdered(i);
		}

		super.Update(timeSlice);

		foreach (SCR_MapMarkerBase marker : heldBack)
		{
			m_aStaticMarkers.Insert(marker);
		}
	}
}
