FROM python:3.14-slim
WORKDIR /app
COPY pyproject.toml .
COPY secmaster ./secmaster
RUN pip install --no-cache-dir .
ENTRYPOINT ["python", "-m", "secmaster.loader"]
