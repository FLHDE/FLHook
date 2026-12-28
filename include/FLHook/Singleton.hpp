#pragma once

#include <memory>

/** @brief A class with only one object. */
template<typename T>
class Singleton
{
	// Only the class itself can be derived from this, as in class Example : public Singleton<Example>
	Singleton() = default;
	friend T;

	/**
	 * @brief Keeps the object, which is created by the first call.
	 * @return Where the object is.
	 */
	static std::unique_ptr<T>& GetOwner()
	{
		static std::unique_ptr<T> object(new T());
		return object;
	}

  public:
	/**
	 * @brief The only object of this class.
	 * @return The object.
	 */
	static T* Get() { return GetOwner().get(); }

	/**
	 * @brief The only object of this class, as a reference.
	 * @return The object.
	 */
	static T& GetRef() { return *Get(); }

	/**
	 * @brief The only object of this class, for those who don't change it.
	 * @return The object.
	 */
	static const T* GetConst() { return Get(); }

	/**
	 * @brief Replaces the only object of this class, for example when settings are read again.
	 * @param newObject The new object.
	 */
	static void Replace(std::unique_ptr<T> newObject) { GetOwner() = std::move(newObject); }
};
