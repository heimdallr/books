#pragma once

#include "Hypodermic/Hypodermic.h"

#include "export/unit-test-util.h"

namespace HomeCompa::Test {

class UNIT_TEST_UTIL_EXPORT DI
{
public:
	DI(const std::function<void(Hypodermic::ContainerBuilder& builder, std::shared_ptr<Hypodermic::Container>& container)>& init);
	~DI();

public:
	template <typename T>
	std::shared_ptr<T> Resolve() const
	{
		return m_container->resolve<T>();
	}

private:
	std::shared_ptr<Hypodermic::Container> m_container;
};

}
