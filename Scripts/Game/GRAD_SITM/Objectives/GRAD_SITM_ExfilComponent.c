//------------------------------------------------------------------------------------------------
class GRAD_SITM_ExfilComponentClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! What one timer step of an exfil did. Returned by GRAD_SITM_ExfilComponent.ServerStep.
enum GRAD_SITM_EExfilEvent
{
	NONE,
	STARTED,     //!< the timer started running (first step with control, also after a reset)
	RESET,       //!< 40 s without control: progress lost
	COMPLETED    //!< the hold time is reached
}

//------------------------------------------------------------------------------------------------
//! One fixed exfil per hunter side. Its task shows only to that side, and only while that side holds
//! the sack. The timer runs while the sack is within 120 m and that side outnumbers all others
//! there. 300 s needed, reset after 40 s out of control. If another side takes the sack, progress
//! is lost and that side gets its own task. An exfil running at minute 60 may still finish.
//!
//! This component only keeps the timer state (server). WHO holds the sack, the counting of players
//! and the tasks are done by GRAD_SITM_ExfilManager, which calls ServerStep once per second.
//! No replication needed: the progress is shown by the exfil task's progress bar.
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_ExfilComponent : ScriptComponent
{
	//! Which hunter side owns this exfil. Set on the placed prefab.
	[Attribute("0", UIWidgets.ComboBox, "Owning hunter side", "", ParamEnumArray.FromEnum(GRAD_SITM_ESide), category: "Santa in the Mist")]
	protected GRAD_SITM_ESide m_eSide;

	//! Server: seconds of control collected, 0..EXFIL_HOLD_SECONDS.
	protected float m_fProgress;

	//! Server: seconds since this side last had control (only counts while the timer was running).
	protected float m_fLostSeconds;

	//! Server: the timer has started and was not reset since.
	protected bool m_bRunning;

	//! Server: the hold time was reached. Stays true until the next round.
	protected bool m_bCompleted;

	protected static ref array<GRAD_SITM_ExfilComponent> s_aAll = {};

	//------------------------------------------------------------------------------------------------
	GRAD_SITM_ESide GetSide()
	{
		return m_eSide;
	}

	//------------------------------------------------------------------------------------------------
	static array<GRAD_SITM_ExfilComponent> GetAll()
	{
		return s_aAll;
	}

	//------------------------------------------------------------------------------------------------
	//! The timer is running (also during the grace time of a short loss of control) and not finished.
	bool IsTimerRunning()
	{
		return m_bRunning && !m_bCompleted;
	}

	//------------------------------------------------------------------------------------------------
	bool IsCompleted()
	{
		return m_bCompleted;
	}

	//------------------------------------------------------------------------------------------------
	//! 0..1 of the hold time.
	float GetProgressFraction()
	{
		return Math.Clamp(m_fProgress / GRAD_SITM_Config.EXFIL_HOLD_SECONDS, 0, 1);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		s_aAll.Insert(this);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		s_aAll.RemoveItem(this);
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: one step of the timer.
	//! \param[in] seconds length of the step
	//! \param[in] inControl the sack is within the radius AND this side has more living players there
	//!            than every other side
	//! \return what happened (STARTED, RESET, COMPLETED or NONE)
	GRAD_SITM_EExfilEvent ServerStep(float seconds, bool inControl)
	{
		if (m_bCompleted)
			return GRAD_SITM_EExfilEvent.NONE;

		if (inControl)
		{
			m_fLostSeconds = 0;

			GRAD_SITM_EExfilEvent result = GRAD_SITM_EExfilEvent.NONE;
			if (!m_bRunning)
			{
				m_bRunning = true;
				result = GRAD_SITM_EExfilEvent.STARTED;
			}

			m_fProgress += seconds;
			if (m_fProgress >= GRAD_SITM_Config.EXFIL_HOLD_SECONDS)
			{
				m_fProgress = GRAD_SITM_Config.EXFIL_HOLD_SECONDS;
				m_bCompleted = true;
				return GRAD_SITM_EExfilEvent.COMPLETED;
			}
			return result;
		}

		// No control: progress pauses; after too long it is lost.
		if (m_bRunning)
		{
			m_fLostSeconds += seconds;
			if (m_fLostSeconds >= GRAD_SITM_Config.EXFIL_RESET_AFTER_LOST_S)
			{
				ServerClearProgress();
				return GRAD_SITM_EExfilEvent.RESET;
			}
		}
		return GRAD_SITM_EExfilEvent.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: progress lost (another side took the sack, 40 s without control, new round). Returns
	//! true if the timer had been running, so the caller can announce the reset.
	bool ServerClearProgress()
	{
		bool wasRunning = m_bRunning && !m_bCompleted;
		m_fProgress = 0;
		m_fLostSeconds = 0;
		m_bRunning = false;
		return wasRunning;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: new round.
	void ServerResetRound()
	{
		ServerClearProgress();
		m_bCompleted = false;
	}
}
