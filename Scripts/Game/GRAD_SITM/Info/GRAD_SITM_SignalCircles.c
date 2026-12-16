//------------------------------------------------------------------------------------------------
//! Client: draws a circle on the map for every live sack signal (GRAD_SITM_Markers keeps the list).
//! The circle is centred on the signal's marker and has the signal's radius, so the real sack is
//! somewhere inside it. The newest shout circle and the newest sack signal circle are red (the current
//! positions), older ones gray.
//!
//! No map config entry and no layout are needed: the class listens to SCR_MapEntity's static
//! open / close events (same as GRAD_BC GRAD_IconMarkerUI), creates one CanvasWidget in the map
//! frame in code (widget creation as in GRAD_Endgame_ReplayMapLayer.OnMapOpen, canvas type from
//! WidgetType.CanvasWidgetTypeID) and fills it with draw commands (PolygonDrawCommand /
//! LineDrawCommand, as in GRAD_Endgame_MapMarkerLayer and COALITION's COA_ShapeMarker). Screen
//! position and size come from SCR_MapEntity.WorldToScreen and GetCurrentZoom, like the Endgame
//! map layer. Redrawn every frame while the map is open and there is something to draw.
//!
//! If the circles do not show or sit in the wrong place, the plain time-stamped markers still work
//! (GRAD_SITM_Markers); this class can then simply be left unused.
//!
//! NOT COMPILED YET (written without Workbench). Position and scale of the canvas need a look in
//! the map.
class GRAD_SITM_SignalCircles
{
	protected static ref GRAD_SITM_SignalCircles s_Instance;

	protected static const int SEGMENTS = 48;
	protected static const int FILL_COLOR = 0x28FF5030;   //!< ARGB, faint orange-red
	protected static const int RING_COLOR = 0xFFFF5030;
	protected static const int OLD_FILL_COLOR = 0x20808080;   //!< outdated positions
	protected static const int OLD_RING_COLOR = 0xC0909090;
	protected static const float RING_WIDTH = 2;

	protected bool m_bSubscribed;
	protected CanvasWidget m_wCanvas;
	protected ref array<ref CanvasWidgetCommand> m_aCommands = new array<ref CanvasWidgetCommand>();

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_SignalCircles GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_SignalCircles();
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the list of signals changed. Subscribes to the map events once; if the map is open
	//! right now, the canvas is made now.
	void OnSignalsChanged()
	{
		if (!m_bSubscribed)
		{
			SCR_MapEntity.GetOnMapOpen().Insert(OnMapOpen);
			SCR_MapEntity.GetOnMapClose().Insert(OnMapClose);
			m_bSubscribed = true;
		}

		if (m_wCanvas)
			return;

		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (mapEntity && mapEntity.IsOpen())
			CreateCanvas(mapEntity);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMapOpen(MapConfiguration config)
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (mapEntity)
			CreateCanvas(mapEntity);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMapClose(MapConfiguration config)
	{
		DestroyCanvas();
	}

	//------------------------------------------------------------------------------------------------
	protected void CreateCanvas(notnull SCR_MapEntity mapEntity)
	{
		DestroyCanvas();

		// Nothing to draw: no canvas, no per frame work.
		if (GRAD_SITM_Markers.GetInstance().GetClientSignals().IsEmpty())
			return;

		Widget parentWidget = mapEntity.GetMapMenuRoot();
		if (!parentWidget)
			return;

		m_wCanvas = CanvasWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.CanvasWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR, Color.White, 0, parentWidget));
		if (!m_wCanvas)
			return;

		FrameSlot.SetAnchorMin(m_wCanvas, 0, 0);
		FrameSlot.SetAnchorMax(m_wCanvas, 1, 1);
		FrameSlot.SetOffsets(m_wCanvas, 0, 0, 0, 0);

		GetGame().GetCallqueue().Remove(Redraw);
		GetGame().GetCallqueue().CallLater(Redraw, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void DestroyCanvas()
	{
		GetGame().GetCallqueue().Remove(Redraw);

		if (m_wCanvas)
			m_wCanvas.RemoveFromHierarchy();
		m_wCanvas = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Every frame while the map is open: rebuild the draw commands from the live signals.
	protected void Redraw()
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!m_wCanvas || !mapEntity || !mapEntity.IsOpen())
		{
			DestroyCanvas();
			return;
		}

		array<ref GRAD_SITM_SignalData> signals = GRAD_SITM_Markers.GetInstance().GetClientSignals();
		if (signals.IsEmpty())
		{
			DestroyCanvas();
			return;
		}

		// The current positions: the newest shout and the newest sack signal (ids count up).
		int newestShout = -1;
		int newestSack = -1;
		foreach (GRAD_SITM_SignalData data : signals)
		{
			if (data.IsShout())
				newestShout = Math.Max(newestShout, data.m_iId);
			else
				newestSack = Math.Max(newestSack, data.m_iId);
		}

		// Gray ones first, so the red ones are drawn on top.
		m_aCommands.Clear();
		foreach (GRAD_SITM_SignalData old : signals)
		{
			if (old.m_iId != newestShout && old.m_iId != newestSack)
				AddCircle(mapEntity, old.m_vPos, old.m_fRadius, OLD_FILL_COLOR, OLD_RING_COLOR);
		}

		foreach (GRAD_SITM_SignalData current : signals)
		{
			if (current.m_iId == newestShout || current.m_iId == newestSack)
				AddCircle(mapEntity, current.m_vPos, current.m_fRadius, FILL_COLOR, RING_COLOR);
		}

		m_wCanvas.SetDrawCommands(m_aCommands);
	}

	//------------------------------------------------------------------------------------------------
	//! A faint filled disc with a ring, in screen coordinates (WorldToScreen, zoom = pixels per metre).
	protected void AddCircle(notnull SCR_MapEntity mapEntity, vector center, float radiusMeters, int fillColor, int ringColor)
	{
		float centerX, centerY;
		mapEntity.WorldToScreen(center[0], center[2], centerX, centerY, true);
		float radius = radiusMeters * mapEntity.GetCurrentZoom();

		PolygonDrawCommand fill = new PolygonDrawCommand();
		fill.m_iColor = fillColor;
		fill.m_Vertices = new array<float>;

		LineDrawCommand ring = new LineDrawCommand();
		ring.m_iColor = ringColor;
		ring.m_fWidth = RING_WIDTH;
		ring.m_bShouldEnclose = true;
		ring.m_Vertices = new array<float>;

		for (int i = 0; i < SEGMENTS; i++)
		{
			float theta = i * (Math.PI2 / SEGMENTS);
			float x = centerX + radius * Math.Cos(theta);
			float y = centerY + radius * Math.Sin(theta);
			fill.m_Vertices.Insert(x);
			fill.m_Vertices.Insert(y);
			ring.m_Vertices.Insert(x);
			ring.m_Vertices.Insert(y);
		}

		m_aCommands.Insert(fill);
		m_aCommands.Insert(ring);
	}
}
