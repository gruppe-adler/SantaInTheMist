//------------------------------------------------------------------------------------------------
//! Client: draws a circle on the map for every live sack signal (GRAD_SITM_Markers keeps the list).
//! The circle is centred on the signal's marker and has the signal's radius, so the real sack is
//! somewhere inside it.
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

		m_aCommands.Clear();
		foreach (GRAD_SITM_SignalData entry : signals)
			AddCircle(mapEntity, entry.m_vPos, entry.m_fRadius);

		m_wCanvas.SetDrawCommands(m_aCommands);
	}

	//------------------------------------------------------------------------------------------------
	//! A faint filled disc with a ring, in screen coordinates (WorldToScreen, zoom = pixels per metre).
	protected void AddCircle(notnull SCR_MapEntity mapEntity, vector center, float radiusMeters)
	{
		float centerX, centerY;
		mapEntity.WorldToScreen(center[0], center[2], centerX, centerY, true);
		float radius = radiusMeters * mapEntity.GetCurrentZoom();

		PolygonDrawCommand fill = new PolygonDrawCommand();
		fill.m_iColor = FILL_COLOR;
		fill.m_Vertices = new array<float>;

		LineDrawCommand ring = new LineDrawCommand();
		ring.m_iColor = RING_COLOR;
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
