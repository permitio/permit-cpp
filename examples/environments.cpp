// Copies an environment into a new one, lists the environments of the project and deletes the copy.
// It needs PERMIT_API_KEY with the API key of the organization or of the project `shop`, and in
// this project an environment `staging`. If there is already one with the key `testing`, nothing
// changes.

#include <chrono>
#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/environments.h>

int main() {
  try {
    const permit::Client client;
    const permit::EnvironmentsService environments = client.environments();

    permit::EnvironmentCopyTarget target;
    target.new_environment = permit::EnvironmentCreate("testing", "Testing");
    permit::TaskResultEnvironmentRead task =
        environments.start_copy("shop", "staging", permit::EnvironmentCopy(target));
    // Each call waits up to 20 seconds for the end of the copy.
    while (task.status == permit::TaskStatus::processing) {
      task =
          environments.get_copy_result("shop", "staging", task.task_id, std::chrono::seconds(20));
    }
    if (task.status != permit::TaskStatus::success) {
      std::cerr << "The copy failed: " << (task.error ? task.error->message : "no reason") << '\n';
      return 1;
    }

    for (const permit::EnvironmentRead& environment : environments.all("shop")) {
      std::cout << environment.key << ": " << environment.name << '\n';
    }

    // This deletes the environment with all its data.
    environments.remove("shop", "testing");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
