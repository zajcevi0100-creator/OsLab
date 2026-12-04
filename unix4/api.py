import json, os, time, uuid
import pika, redis
from flask import Flask, jsonify, request

app = Flask(__name__)
RMQ_HOST = os.getenv("RABBITMQ_HOST", "localhost")
RMQ_USER = os.getenv("RABBITMQ_USER", "app")
RMQ_PASS = os.getenv("RABBITMQ_PASSWORD", "app_password")
R_HOST = os.getenv("REDIS_HOST", "localhost")
R_PORT = int(os.getenv("REDIS_PORT", "6379"))
Q_NAME = "text_tasks"

db = redis.Redis(host=R_HOST, port=R_PORT, decode_responses=True)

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
			return conn, ch
		except pika.exceptions.AMQPError:
			print("RabbitMQ недоступен, повтор через 3 секунды")
			time.sleep(3)
@app.get("/")
def index():
	return jsonify({"service": "Text analysis", "endpoints": ["POST /tasks", "GET /tasks/<id>", "GET /health"]})

@app.get("/health")
def health():
	try:
		db.ping()
		return jsonify({"status": "ok"}) 
	except redis.RedisError:
		return jsonify({"status": "error"}), 503
@app.post("/tasks")
def post_task():
	data = request.get_json(silent=True)
	if not isinstance(data, dict) or not isinstance(data.get("text"), str):
		return jsonify({"error": "Ожидается JSON с полем text"}), 400
	text = data["text"]
	if not text.strip():
		return jsonify({"error": "Текст пуст"}), 400
	tid = str(uuid.uuid4())
	db.set(f"task:{tid}", json.dumps({"status": "queued"}, ensure_ascii=False), ex=86400)
	msg = {"task_id": tid, "text": text}
	conn, ch = rmq_connect()
	try:
		ch.basic_publish(exchange="", routing_key=Q_NAME,
			body=json.dumps(msg, ensure_ascii=False).encode("utf-8"),
			properties=pika.BasicProperties(delivery_mode=2, content_type="application/json"))
	except pika.exceptions.AMQPError:
		db.set(f"task:{tid}", json.dumps({"status": "error"}, ensure_ascii=False), ex=86400)
		return jsonify({"error": "Брокер недоступен"}), 503
	finally:
		if conn.is_open:
			conn.close()
	return jsonify({"task_id": tid, "status": "queued", "check": f"/tasks/{tid}"}), 202
@app.get("/tasks/<tid>")
def read_task(tid):
	raw = db.get(f"task:{tid}")
	if raw is None:
		return jsonify({"error": "Задача не найдена"}), 404
	return jsonify({"task_id": tid, **json.loads(raw)})
if __name__ == "__main__":
	app.run(host="0.0.0.0", port=5000)
