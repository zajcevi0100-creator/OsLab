import json, os, signal, socket, time
import pika, redis
RMQ_HOST = os.getenv("RABBITMQ_HOST", "localhost")
RMQ_USER = os.getenv("RABBITMQ_USER", "app")
RMQ_PASS = os.getenv("RABBITMQ_PASSWORD", "app_password")
R_HOST = os.getenv("REDIS_HOST", "localhost")
R_PORT = int(os.getenv("REDIS_PORT", "6379"))
Q_NAME = "text_tasks"
W_NAME = socket.gethostname()
db = redis.Redis(host=R_HOST, port=R_PORT, decode_responses=True)
stop_requested = False
def on_signal(signum, frame):
	global stop_requested
	print(f"Сиганл {signum}: доделываю текущую задачу и завершаюсь")
	stop_requested = True
signal.signal(signal.SIGTERM, on_signal)
signal.signal(signal.SIGINT, on_signal)
def rmq_connect():
	cred = pika.PlainCredentials(RMQ_USER, RMQ_PASS)
	params = pika.ConnectionParameters(
		host=RMQ_HOST, credentials=cred,
		heartbeat=30, blocked_connection_timeout=30
	)
	while True:
		try:
			conn = pika.BlockingConnection(params)
			ch = conn.channel()
			ch.queue_declare(queue=Q_NAME, durable=True)
			ch.basic_qos(prefetch_count=1)
			return conn, ch
		except pika.exceptions.AMQPError:
			print("RabbitMQ недоступен, повтор через 3 секунды")
			time.sleep(3)

def text_stats(text):
	words = text.split()
	uniq = {w.casefold() for w in words}
	return {
		"chars": len(text),
		"words": len(words),
		"lines": len(text.splitlines()) if text else 0,
		"uniq": len(uniq)
	}
def on_msg(ch, method, props, body):
	try:
		msg = json.loads(body.decode("utf-8"))
		tid = msg["task_id"]
		res = text_stats(msg["text"])
		db.set(f"task:{tid}",
			json.dumps({"status": "completed", "result": res, "by": W_NAME}, ensure_ascii=False),
			ex=86400)
		print(f"Задача {tid} обработана {W_NAME}")
		ch.basic_ack(delivery_tag=method.delivery_tag) 
	except Exception as e:
		print(f"Ошибка: {e}")
		ch.basic_nack(delivery_tag=method.delivery_tag, requeue=False)
def main():
	global stop_requested
	while not stop_requested:
		conn, ch = rmq_connect()
		try:
			ch.basic_consume(queue=Q_NAME, on_message_callback=on_msg)
			print(f"Работник {W_NAME} ждёт задачи")
			while not stop_requested:
				conn.process_data_events(time_limit=1)
		except pika.exceptions.AMQPError as e:
			print(f"Соединение потеряно: {e}")
			time.sleep(3)
		finally:
			if conn.is_open:
				conn.close()
	print(f"Работник {W_NAME} завершён")
if __name__ == "__main__":
	main()
