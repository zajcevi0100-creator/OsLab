# Лаба 4 - сервис анализа текста

Сервис анализа текста. API принимает текст, worker обрабатывает, RabbitMQ распределяет, Redis хранит результат.

## Внутри

- `api.py` - Flask, принимает задачи
- `worker.py` - читает очередь, считает статистику
- `rabbitmq` - брокер, очередь `text_tasks`
- `redis` - результаты, TTL 24 часа

## Запуск

docker compose up -d --build --scale worker=2
docker compose ps

## Отправить задачу

curl -X POST http://localhost:5000/tasks -H 'Content-Type: application/json' -d '{"text":"Hello world\nHello Docker"}'

Скопировать `task_id`, потом:

curl http://localhost:5000/tasks/ВАШ_TASK_ID

Сначала `queued`, потом `completed` с результатом.

## Масштабирование

docker compose up -d --scale worker=5
docker compose logs -f worker

В логах видно, что задачи обрабатывают разные контейнеры.

## RabbitMQ

http://localhost:15672 - логин `app`, пароль `app_password`

## Остановка

docker compose down
