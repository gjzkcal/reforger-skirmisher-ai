//! 起動の指定 (-skmtSuite) のケースを、1つずつ順に流す。ケースの中身と状態は、ケースのクラス (SKMT_Case) が持つ
class SKMT_Runner
{
	protected static ref SKMT_Runner s_Instance;

	protected ref array<string> m_aCases = {};
	protected int m_iIndex = -1;
	protected ref SKMT_Case m_Case;

	//------------------------------------------------------------------------------------------------
	static void Start()
	{
		s_Instance = new SKMT_Runner();
		s_Instance.Begin();
	}

	//------------------------------------------------------------------------------------------------
	static void CloseGame()
	{
		GetGame().RequestClose();
	}

	//------------------------------------------------------------------------------------------------
	//! いま流しているケース。本体の出来事を伝える書き換え (Hooks/) が使う。終わったケースは返さない。
	//! 次のケースに移るまでの間に届いた出来事を、終わったケースの記録に入れたり、本体の動きを変え続けたりしないため
	static SKMT_Case GetCurrentCase()
	{
		if (!s_Instance || !s_Instance.m_Case || s_Instance.m_Case.IsEnded())
			return null;

		return s_Instance.m_Case;
	}

	//------------------------------------------------------------------------------------------------
	//! ゲームの更新ごとに呼ばれる (Hooks/ArmaReforgerScripted.c)。ケースの予約は、ケースが持つキューに積むので、
	//! ここで進める。ケースが終わると、キューごと捨てるので、残った予約が、次のケースの最中に動くことはない
	static void Tick(float timeslice)
	{
		if (s_Instance && s_Instance.m_Case)
			s_Instance.m_Case.TickQueue(timeslice);
	}

	//------------------------------------------------------------------------------------------------
	//! ケースが FINISH の行を出した後に呼ぶ。片付けと次のケースは、少し待ってから始める
	static void OnCaseEnded()
	{
		if (s_Instance)
			GetGame().GetCallqueue().CallLater(s_Instance.Next, 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		// AI の処理はサーバーでだけ動かす方針。クライアントで分隊を出すと、サーバーと食い違う
		if (!Replication.IsServer())
		{
			SKMT_Log.Line("SKIP,not server");
			return;
		}

		string suite;
		System.GetCLIParam("skmtSuite", suite);
		// ALL は1時間を超えるので、指定を忘れたときは、短い組にする
		if (suite.IsEmpty())
			suite = SKMT_Cases.BASIC;

		array<string> tokens = {};
		suite.Split("+", tokens, true);
		foreach (string token : tokens)
		{
			SKMT_Cases.Expand(token, m_aCases);
		}

		SKMT_Log.Line(string.Format("BEGIN,cases=%1,server=%2", m_aCases.Count(), Replication.IsServer()));
		// 1件も流さずに END まで進むと、FAIL の行がないので、tools/test.sh が合格にする
		if (m_aCases.IsEmpty())
			SKMT_Log.Line(string.Format("FAIL,%1,no cases", suite));

		Next();
	}

	//------------------------------------------------------------------------------------------------
	protected void Next()
	{
		if (m_Case)
		{
			m_Case.Cleanup();
			m_Case = null;
		}

		// 戦闘の場所の記録は、分隊が消えても残る。残すと、後のケースの分隊が、目的地の近くの記録に反応する
		SKM_FightSites.Clear();

		m_iIndex++;
		if (m_iIndex >= m_aCases.Count())
		{
			SKMT_Log.Line("END");
			if (System.IsCLIParam("skmtAutoExit"))
				GetGame().GetCallqueue().CallLater(CloseGame, 3000);

			return;
		}

		string name = m_aCases[m_iIndex];
		SKMT_Log.Line("CASE," + name);
		m_Case = SKMT_Cases.Create(name);
		if (!m_Case)
		{
			SKMT_Log.Line(string.Format("FAIL,%1,unknown case", name));
			SKMT_Log.Line("FINISH," + name);
			OnCaseEnded();
			return;
		}

		m_Case.Begin(name);
	}
}
