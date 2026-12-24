#pragma once

#include <memory>

/** @brief A class with only one object. */
template<typename T>
class Singleton
{
	// Only the class itself can be derived from this, as in class Example : public Singleton<Example>
	Singleton() = default;
	friend T;

  public:
	/**
	 * @brief The only object of this class, which is created by the first call.
	 * @param o Replaces the object. Can be null.
	 * @return The object.
	 */
	static T* i(std::unique_ptr<T>* o = nullptr)
	{
		static std::unique_ptr<T> i = std::unique_ptr<T>(new T());
		if (o)
		{
			i = std::move(*o);
		}
		return i.get();
	}

	/**
	 * @brief The only object of this class, which is created by the first call.
	 * @param o Replaces the object. Can be null.
	 * @return The object.
	 */
	static T& ir(std::unique_ptr<T>* o = nullptr) { return *i(o); }

	/**
	 * @brief The only object of this class, for those who don't change it.
	 * @return The object.
	 */
	static const T* c() { return i(); }
};
