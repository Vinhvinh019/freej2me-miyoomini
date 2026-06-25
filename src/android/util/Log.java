package android.util;

public  class Log {
	static Boolean debug=false;
	public static void  e(String a,String b, Exception e)
	{
		System.err.println(a+":"+b);
		if (e != null)
		{
			e.printStackTrace();
		}
	}
	public static void  e(String a,String b)
	{
		if(debug)
		{
			System.out.println(a+":"+b);
		}
	}
	
	public static void  d(String a,String b)
	{
		if(debug)
		{
			System.out.println(a+":"+b);
		}
	}
	
	public static void  w(String a,String b)
	{
		if(debug)
		{
			System.out.println(a+":"+b);
		}
	}
}